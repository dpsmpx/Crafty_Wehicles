extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Energy = preload("res://scripts/simulation/energy.gd")
const Damage = preload("res://scripts/simulation/damage_state.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")

var bodies: Array[VehicleBody3D] = []
var joints: Array[PinJoint3D] = []
var driver: VehicleBody3D
var damage = Damage.new()
var energy = Energy.new()
var link_states: Array[Dictionary] = []
var debris: Array[RigidBody3D] = []
var prior_velocity: Dictionary = {}
var impact_cooldown: Dictionary = {}
var damage_queue: Array[Dictionary] = []
const MAX_DEBRIS := 24

func setup(model, spawn: Vector3) -> bool:
	var plan := Connections.plan(model)
	if not plan.get("error", "").is_empty():
		return false
	for group in plan["groups"]:
		var subset = Blueprint.new()
		var payload: Dictionary = model.encode()
		var selected: Array = []
		for row in payload["parts"]:
			var cell := Vector3i(row["cell"][0], row["cell"][1], row["cell"][2])
			if group.has(cell):
				selected.append(row)
		payload["parts"] = selected
		if not subset.decode(payload):
			return false
		var body := Factory.create(subset)
		body.position = spawn
		add_child(body)
		bodies.append(body)
		for id in body.get_meta("runtime_parts"):
			damage.register_part(id, body.get_meta("runtime_parts")[id]["kind"])
		prior_velocity[body] = Vector3.ZERO
		impact_cooldown[body] = 0.0
	driver = bodies[plan["root"]]
	driver.set_meta("requires_cab", true)
	for link in plan["links"]:
		var joint := PinJoint3D.new()
		joint.position = spawn + link["pivot"]
		add_child(joint)
		joint.exclude_nodes_from_collision = true
		joint.node_a = joint.get_path_to(bodies[link["a"]])
		joint.node_b = joint.get_path_to(bodies[link["b"]])
		joints.append(joint)
		link_states.append({"a": bodies[link["a"]], "b": bodies[link["b"]], "part_a": link["part_a"], "part_b": link["part_b"], "pivot": link["pivot"], "joint": joint, "broken": false, "manual": false})
	energy.setup(bodies)
	return true

func apply_input(throttle: float, steer: float, braking: bool, delta: float = 1.0 / 60.0) -> void:
	step_energy(throttle if not braking else 0.0, delta)
	Factory.apply_input(driver, throttle, steer, braking)
	for body in bodies:
		if body != driver:
			Factory.apply_input(body, 0, 0, braking)

func cargo_bodies() -> Array[VehicleBody3D]:
	var result: Array[VehicleBody3D] = []
	for body in bodies:
		if float(body.get_meta("cargo_mass", 0.0)) > 0:
			result.append(body)
	return result

func queue_hit(body: VehicleBody3D, position: Vector3, amount: float) -> void:
	if bodies.has(body):
		damage_queue.append({"body": body, "position": position, "amount": amount})

func nearest_part(body: VehicleBody3D, point: Vector3) -> int:
	var local := body.to_local(point)
	var parts: Dictionary = body.get_meta("runtime_parts", {})
	var best := INF
	var chosen := -1
	for id in parts:
		var entry: Dictionary = parts[id]
		var orientation := Orientation.basis(entry["yaw"])
		var delta: Vector3 = orientation.inverse() * (local - Vector3(entry["center"]))
		var half := Vector3(Catalog.size_of(entry["kind"])) * 0.5
		var distance := (delta.abs() - half).max(Vector3.ZERO).length_squared()
		if distance < best:
			best = distance
			chosen = id
	return chosen

func hit_part(body: VehicleBody3D, id: int, amount: float) -> void:
	var parts: Dictionary = body.get_meta("runtime_parts", {})
	if not parts.has(id):
		return
	if damage.hit(id, amount):
		detach_parts(body, disconnected_after(body, id))
	else:
		Factory.refresh(body, damage)

# Keep the cab (or the surviving hitch anchor of a trailer) as the root.
# Wheels are leaves. Everything cut off from that root becomes debris.
func disconnected_after(body: VehicleBody3D, destroyed: int) -> Array[int]:
	var parts: Dictionary = body.get_meta("runtime_parts")
	var graph: Dictionary = body.get_meta("adjacency")
	var root := -1
	for id in parts:
		if id != destroyed and parts[id]["kind"] == "cab":
			root = id
			break
	if root < 0 and body != driver:
		for link in link_states:
			if link["broken"]:
				continue
			var endpoint: int = link["part_a"] if link["a"] == body else (link["part_b"] if link["b"] == body else -1)
			if endpoint != destroyed and parts.has(endpoint):
				root = endpoint
				break
	if root < 0:
		for id in parts:
			if id != destroyed and not Catalog.is_wheel(parts[id]["kind"]):
				root = id
				break
	var seen: Dictionary = {}
	var pending: Array[int] = []
	if root >= 0:
		seen[root] = true
		pending.append(root)
	while not pending.is_empty():
		var id: int = pending.pop_back()
		if Catalog.is_wheel(parts[id]["kind"]):
			continue
		for neighbor in graph.get(id, []):
			if neighbor != destroyed and parts.has(neighbor) and not seen.has(neighbor):
				seen[neighbor] = true
				pending.append(neighbor)
	var detached: Array[int] = []
	for id in parts:
		if not seen.has(id):
			detached.append(id)
	return detached

func detach_parts(body: VehicleBody3D, ids: Array[int]) -> void:
	var parts: Dictionary = body.get_meta("runtime_parts")
	for id in ids:
		if not parts.has(id):
			continue
		var entry: Dictionary = parts[id]
		damage.lose(id)
		for link in link_states:
			if link["part_a"] == id or link["part_b"] == id:
				break_link(link, false)
		if debris.size() < MAX_DEBRIS:
			spawn_fragment(body, entry)
		if is_instance_valid(entry["wheel"]):
			body.remove_child(entry["wheel"])
			entry["wheel"].queue_free()
		else:
			for node in [entry["shape"], entry["visual"]]:
				if is_instance_valid(node):
					body.remove_child(node)
					node.queue_free()
		parts.erase(id)
	energy.invalidate()
	Factory.refresh(body, damage)

func spawn_fragment(source: VehicleBody3D, entry: Dictionary) -> void:
	var fragment := RigidBody3D.new()
	var local_center: Vector3 = entry["center"]
	var orientation := Orientation.basis(entry["yaw"])
	var local_basis := source.global_basis * orientation
	var point := source.to_global(local_center)
	fragment.mass = entry["mass"]
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Catalog.collision_size(entry["kind"])
	shape.shape = box
	fragment.add_child(shape)
	var mesh := Visuals.part(entry["kind"])
	mesh.position = -Catalog.local_center(entry["kind"])
	fragment.add_child(mesh)
	add_child(fragment)
	fragment.global_transform = Transform3D(local_basis, point)
	fragment.linear_velocity = source.linear_velocity + source.angular_velocity.cross(point - source.to_global(source.center_of_mass))
	fragment.angular_velocity = source.angular_velocity
	fragment.add_collision_exception_with(source)
	debris.append(fragment)

func break_link(link: Dictionary, manual: bool) -> void:
	if link["broken"]:
		return
	var joint: PinJoint3D = link["joint"]
	if is_instance_valid(joint):
		joints.erase(joint)
		remove_child(joint)
		joint.queue_free()
	link["joint"] = null
	link["broken"] = true
	link["manual"] = manual

func toggle_hitch() -> bool:
	for link in link_states:
		if not link["broken"]:
			break_link(link, true)
			return true
	for link in link_states:
		if not link["manual"] or damage.ratio(link["part_a"]) <= 0 or damage.ratio(link["part_b"]) <= 0:
			continue
		var a: VehicleBody3D = link["a"]
		var b: VehicleBody3D = link["b"]
		var pivot: Vector3 = link["pivot"]
		var pa := a.to_global(pivot)
		var pb := b.to_global(pivot)
		if pa.distance_to(pb) > 0.65 or (a.linear_velocity - b.linear_velocity).length() > 1.0:
			continue
		var joint := PinJoint3D.new()
		add_child(joint)
		joint.global_position = (pa + pb) * 0.5
		joint.exclude_nodes_from_collision = true
		joint.node_a = joint.get_path_to(a)
		joint.node_b = joint.get_path_to(b)
		link["joint"] = joint
		link["broken"] = false
		link["manual"] = false
		joints.append(joint)
		return true
	return false

func step_damage(delta: float) -> void:
	for item in damage_queue:
		var body: VehicleBody3D = item["body"]
		var id := nearest_part(body, item["position"])
		if id >= 0:
			hit_part(body, id, item["amount"])
	damage_queue.clear()
	# Conservative arcade impact estimate: sudden velocity loss with contact.
	for body in bodies:
		impact_cooldown[body] = maxf(0.0, float(impact_cooldown[body]) - delta)
		var previous: Vector3 = prior_velocity[body]
		var change := previous - body.linear_velocity
		prior_velocity[body] = body.linear_velocity
		if change.length() > 7.0 and impact_cooldown[body] <= 0 and body.get_contact_count() > 0:
			var point := body.to_global(body.center_of_mass) + change.normalized() * 3.0
			var id := nearest_part(body, point)
			if id >= 0:
				hit_part(body, id, (change.length() - 7.0) * 9.0)
			impact_cooldown[body] = 0.4
	for link in link_states:
		if link["broken"]:
			continue
		var a: VehicleBody3D = link["a"]
		var b: VehicleBody3D = link["b"]
		var pivot: Vector3 = link["pivot"]
		if a.to_global(pivot).distance_to(b.to_global(pivot)) > 1.5:
			break_link(link, false)

func combat_disabled() -> bool:
	for entry in driver.get_meta("runtime_parts", {}).values():
		if entry["kind"] == "cab":
			return false
	return true

func step_energy(throttle: float, delta: float) -> void:
	energy.begin_tick(bodies, damage, delta)
	for body in bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		var power := 0.0
		var ids: Array = parts.keys()
		ids.sort()
		for id in ids:
			var entry: Dictionary = parts[id]
			var spec: Dictionary = Catalog.TYPES[entry["kind"]]
			if entry["kind"] == "electric_motor":
				var demand := float(spec["draw"]) * absf(throttle) * delta
				var fraction: float = energy.consume(id, demand)
				power += float(spec["power"]) * damage.ratio(id) * fraction
			elif not spec.get("electric", false):
				power += float(spec.get("power", 0.0)) * damage.ratio(id)
		for id in ids:
			var entry: Dictionary = parts[id]
			if entry["kind"] != "lamp":
				continue
			var fraction: float = energy.consume(id, float(Catalog.TYPES["lamp"]["draw"]) * delta)
			var visual: Node3D = entry["visual"]
			if visual.has_node("LampGlow"):
				var glow: MeshInstance3D = visual.get_node("LampGlow")
				var mat: StandardMaterial3D = glow.material_override
				mat.emission_enabled = fraction > 0.01
				mat.emission_energy_multiplier = fraction * 1.8
		body.set_meta("drive_power", 0.0 if body == driver and combat_disabled() else power)
	energy.end_tick()
