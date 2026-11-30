extends Node3D

const GameAudio = preload("res://scripts/audio/game_audio.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
signal shot_trace(start: Vector3, finish: Vector3)
var states: Dictionary = {}
var traces: Array[Dictionary] = []
var shots := 0
var hits := 0
const TRACE_LIMIT := 32

func register_assembly(assembly) -> void:
	for body in assembly.bodies:
		for mount in body.get_meta("weapon_mounts", []):
			var spec: Dictionary = Catalog.TYPES[mount["kind"]]
			var key := str(body.get_instance_id()) + ":" + str(mount["id"])
			states[key] = {"body": body, "id": mount["id"], "magazine": int(spec["magazine"]), "reserve": int(spec["reserve"]), "cooldown": 0.0, "reload": 0.0, "angle": 0.0, "kind": mount["kind"]}

func advance(delta: float) -> void:
	for state in states.values():
		state["cooldown"] = maxf(0.0, float(state["cooldown"]) - delta)
		if state["reload"] > 0.0:
			state["reload"] = maxf(0.0, float(state["reload"]) - delta)
			if state["reload"] <= 0.0:
				var spec: Dictionary = Catalog.TYPES[state["kind"]]
				var count := mini(int(spec["magazine"]) - int(state["magazine"]), int(state["reserve"]))
				state["magazine"] += count
				state["reserve"] -= count
	for i in range(traces.size() - 1, -1, -1):
		traces[i]["time"] -= delta
		if traces[i]["time"] <= 0:
			traces[i]["node"].queue_free()
			traces.remove_at(i)

func request_reload(state: Dictionary) -> void:
	var spec: Dictionary = Catalog.TYPES[state["kind"]]
	if state["reload"] <= 0 and state["reserve"] > 0 and state["magazine"] < spec["magazine"]:
		state["reload"] = spec["reload"]
		GameAudio.emit_at(self,"reload",state["body"].global_position,0.55)

func reload_all(assembly) -> void:
	for state in states.values():
		if assembly.bodies.has(state["body"]):
			request_reload(state)

func fire_assembly(assembly, opponents: Array, targets: Array, aim: Vector3, delta: float, trigger: bool) -> Array:
	var destroyed: Array = []
	var exclusions: Array[RID] = []
	for body in assembly.bodies:
		exclusions.append(body.get_rid())
	for body in assembly.bodies:
		for mount in body.get_meta("weapon_mounts", []):
			var key := str(body.get_instance_id()) + ":" + str(mount["id"])
			if not states.has(key):
				continue
			var state: Dictionary = states[key]
			var spec: Dictionary = Catalog.TYPES[mount["kind"]]
			var rotation := Orientation.basis(mount["yaw"])
			var cell := Vector3(mount["cell"])
			var origin: Vector3 = body.to_global(cell + rotation.y * 0.30)
			var facing: Vector3 = body.global_basis * rotation.z
			var can_aim := true
			if spec.get("turret", false):
				var local: Vector3 = rotation.inverse() * (body.global_basis.inverse() * (aim - origin))
				var desired := atan2(local.x, local.z)
				state["angle"] = rotate_toward(float(state["angle"]), desired, delta * 2.5)
				facing = body.global_basis * rotation * Vector3.BACK.rotated(Vector3.UP, state["angle"])
				can_aim = absf(wrapf(desired - float(state["angle"]), -PI, PI)) < 0.15
				var entry: Dictionary = body.get_meta("runtime_parts")[mount["id"]]
				var visual: Node3D = entry["visual"]
				if visual.has_node("TurretHead"):
					visual.get_node("TurretHead").rotation.y = state["angle"]
			if not trigger or not can_aim or state["cooldown"] > 0 or state["reload"] > 0:
				continue
			if state["magazine"] <= 0:
				request_reload(state)
				continue
			state["magazine"] -= 1
			state["cooldown"] = spec["cooldown"]
			shots += 1
			GameAudio.emit_at(self,"shot",origin,clampf(float(spec["damage"])/45.0,0.3,1.0))
			var end := origin + facing.normalized() * float(spec["range"])
			var query := PhysicsRayQueryParameters3D.create(origin, end)
			query.exclude = exclusions
			var result := get_world_3d().direct_space_state.intersect_ray(query)
			if not result.is_empty():
				end = result["position"]
				GameAudio.emit_at(self,"impact",end,0.55)
				var target = result.get("collider")
				for enemy in opponents:
					if enemy.bodies.has(target):
						enemy.queue_hit(target, end, float(spec["damage"]))
						hits += 1
						break
				if targets.has(target) and not destroyed.has(target):
					var hp := int(target.get_meta("hp")) - int(spec["damage"])
					target.set_meta("hp", hp)
					hits += 1
					if hp <= 0:
						destroyed.append(target)
					else:
						var mesh: MeshInstance3D = target.get_child(1)
						mesh.material_override = Visuals.material(Color(0.85, 0.29, 0.30).darkened(1.0 - float(hp) / 75.0))
			shot_trace.emit(origin,end)
			trace(origin, end)
			if state["magazine"] <= 0:
				request_reload(state)
	return destroyed

func trace(start: Vector3, end: Vector3) -> void:
	if traces.size() >= TRACE_LIMIT or start.distance_to(end) < 0.01:
		return
	var beam := Visuals.box(Vector3(0.035, 0.035, start.distance_to(end)), Color(0.9, 0.55, 0.95))
	var material: StandardMaterial3D = beam.material_override
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	beam.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(beam)
	beam.global_position = (start + end) * 0.5
	beam.look_at(end, Vector3.RIGHT if absf((end-start).normalized().dot(Vector3.UP)) > 0.98 else Vector3.UP)
	traces.append({"node": beam, "time": 0.075})

func ammo_summary(assembly) -> String:
	var loaded := 0
	var reserve := 0
	for state in states.values():
		var body: VehicleBody3D = state["body"]
		if assembly.bodies.has(body) and body.get_meta("runtime_parts").has(state["id"]):
			loaded += int(state["magazine"])
			reserve += int(state["reserve"])
	return "%d / %d" % [loaded, reserve]
