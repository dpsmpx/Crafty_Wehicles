extends Node3D

const Weapons = preload("res://scripts/simulation/weapons.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")

const Locale = preload("res://scripts/ui/locale.gd")
var language := "en"
var mode := "sandbox"
var targets: Array[StaticBody3D] = []
var checkpoints: Array[Vector3] = [Vector3(0, 0, 10), Vector3(8, 0, 19), Vector3(-6, 0, 29), Vector3(0, 0, 39)]
var checkpoint_visuals: Array[MeshInstance3D] = []
var checkpoint_index := 0
var elapsed := 0.0
var cooldown := 0.0
var destroyed := 0
var finished := false
var failed := false
var cargo_integrity := 1.0
var range_weapons: Node3D
var range_assembly: Node3D

func setup(id: String) -> void:
	mode = id
	if mode == "battle":
		for pos in [Vector3(0, 1, 13), Vector3(-6, 1, 19), Vector3(6, 1, 26)]:
			var target := StaticBody3D.new()
			target.position = pos
			target.set_meta("hp", 75)
			var collision := CollisionShape3D.new()
			var shape := BoxShape3D.new()
			shape.size = Vector3(1.8, 2, 1.0)
			collision.shape = shape
			target.add_child(collision)
			target.add_child(Visuals.box(shape.size, Color(0.85, 0.29, 0.30)))
			add_child(target)
			targets.append(target)
	elif mode == "cargo":
		for i in range(checkpoints.size()):
			var marker := Visuals.box(Vector3(4, 0.04, 4), Color(0.2, 0.75, 0.4) if i == 0 else Color(0.28, 0.43, 0.55))
			marker.position = checkpoints[i] + Vector3.UP * 0.07
			add_child(marker)
			checkpoint_visuals.append(marker)

func tick(delta: float, body: VehicleBody3D, firing: bool, carriers: Array = [], integrity: float = 1.0, assembly: Node3D = null, group: int=0) -> void:
	if finished or failed:
		return
	elapsed += delta
	if mode == "cargo":
		cargo_integrity = integrity
		if integrity <= 0.0 or (carriers.is_empty() and float(body.get_meta("cargo_mass", 0.0)) <= 0.0):
			failed = true
			return
	cooldown = maxf(0.0, cooldown - delta)
	if mode == "battle" and assembly != null:
		if range_weapons == null:
			range_assembly = assembly
			range_weapons = Weapons.new()
			add_child(range_weapons)
			range_weapons.register_assembly(assembly)
		range_weapons.advance(delta)
		var aim: Vector3 = body.global_position + body.global_basis.z * 30
		if not targets.is_empty():
			aim = targets[0].global_position
		for target in range_weapons.fire_assembly(assembly, [], targets, aim, delta, firing,group):
			targets.erase(target)
			remove_child(target)
			target.queue_free()
			destroyed += 1
		finished = destroyed == 3
	elif mode == "battle" and firing and cooldown <= 0:
		fire(body)
	elif mode == "cargo":
		update_delivery(body, carriers)

func fire(body: VehicleBody3D) -> void:
	var mounts: Array = body.get_meta("weapon_mounts", [])
	for mount in mounts:
		var spec: Dictionary = Catalog.TYPES[mount["kind"]]
		cooldown = maxf(cooldown, float(spec["cooldown"]))
		var cell: Vector3 = Vector3(mount["cell"])
		var rotation := Orientation.basis(mount["yaw"])
		var facing := rotation.z
		var origin := body.to_global(cell + rotation.y * 0.60)
		var direction := (body.global_basis * facing).normalized()
		var query := PhysicsRayQueryParameters3D.create(origin, origin + direction * float(spec["range"]))
		query.exclude = [body.get_rid()]
		var result := get_world_3d().direct_space_state.intersect_ray(query)
		if result.is_empty():
			continue
		var target = result.get("collider")
		if target is StaticBody3D and targets.has(target):
			var hp := int(target.get_meta("hp")) - int(spec["damage"])
			target.set_meta("hp", hp)
			if hp <= 0:
				targets.erase(target)
				remove_child(target)
				target.queue_free()
				destroyed += 1
			else:
				var mesh: MeshInstance3D = target.get_child(1)
				var mat: StandardMaterial3D = mesh.material_override
				mat.albedo_color = Color(0.85, 0.29, 0.30).darkened(1.0 - float(hp) / 75.0)
	if destroyed == 3:
		finished = true

func update_delivery(body: VehicleBody3D, carriers: Array = []) -> void:
	if finished:
		return
	if carriers.is_empty():
		if float(body.get_meta("cargo_mass", 0.0)) <= 0:
			return
		carriers = [body]
	for carrier in carriers:
		if not is_instance_valid(carrier):
			return
		var centers: Array = carrier.get_meta("cargo_centers", [Vector3.ZERO])
		for center in centers:
			var world_point: Vector3 = carrier.to_global(center)
			var flat := Vector3(world_point.x, 0, world_point.z)
			if flat.distance_to(checkpoints[checkpoint_index]) > 3.5:
				return
		if checkpoint_index == checkpoints.size() - 1 and carrier.linear_velocity.length() > 1.5:
			return
	checkpoint_visuals[checkpoint_index].material_override = Visuals.material(Color(0.20, 0.35, 0.27))
	checkpoint_index += 1
	if checkpoint_index == checkpoints.size():
		finished = true
	else:
		checkpoint_visuals[checkpoint_index].material_override = Visuals.material(Color(0.2, 0.75, 0.4))

func summary() -> String:
	if mode == "battle":
		var ammo: String = " | " + Locale.text("Ammo", language) + " " + range_weapons.ammo_summary(range_assembly) if range_weapons != null else ""
		return Locale.text("Targets %d/3 | %.1f s%s", language) % [destroyed, elapsed, Locale.text(" | COMPLETE", language) if finished else ""] + ammo
	if mode == "cargo":
		var result := Locale.text(" | DELIVERED", language) if finished else (Locale.text(" | CARGO LOST", language) if failed else "")
		return Locale.text("Delivery %d/%d | %.1f s | Cargo %d%%%s", language) % [checkpoint_index, checkpoints.size(), elapsed, roundi(cargo_integrity * 100.0), result]
	return ""
