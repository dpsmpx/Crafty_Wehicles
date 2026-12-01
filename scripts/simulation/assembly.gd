extends Node3D

const GameAudio = preload("res://scripts/audio/game_audio.gd")
const Surface = preload("res://scripts/simulation/surface.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const LogicRuntime = preload("res://scripts/simulation/logic_runtime.gd")
const Energy = preload("res://scripts/simulation/energy.gd")
const Damage = preload("res://scripts/simulation/damage_state.gd")
const ActuatorConfig=preload("res://scripts/domain/actuator_config.gd")
const Transmission=preload("res://scripts/simulation/transmission.gd")
var transmission=Transmission.new()
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")

var bodies: Array[VehicleBody3D] = []
var joints: Array[Joint3D] = []
var actuator_index := 0
var switch_index := 0
var effective_throttle := 0.0
var effective_braking := false
var equipment_tick: Callable
var driver: VehicleBody3D
var damage = Damage.new()
var energy = Energy.new()
var automation = LogicRuntime.new()
var link_states: Array[Dictionary] = []
var debris: Array[RigidBody3D] = []
var prior_velocity: Dictionary = {}
var impact_cooldown: Dictionary = {}
# Preserve the existing 1/60 s velocity-loss definition at either solver rate.
const IMPACT_WINDOW:=1.0/60.0
var impact_elapsed:=0.0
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
	for part in model.parts.values():
		if part["kind"]=="cab":
			transmission.setup(part.get("transmission",{}))
			break
	for link in plan["links"]:
		var state := {"a": bodies[link["a"]], "b": bodies[link["b"]], "part_a": link["part_a"], "part_b": link["part_b"], "pivot": link["pivot"], "type": link["type"], "basis": link["basis"], "joint": null, "broken": false, "manual": false, "target": 0.0, "position": 0.0, "powered": 0.0}
		if link["type"]!="hitch":
			for part in model.parts.values():
				if part["id"]==link["part_a"]:
					state["profile"]=ActuatorConfig.profile(part["kind"],part.get("actuator_config",{}))
					state["target"]=state["profile"]["initial"]
					break
		var joint := make_joint(state, spawn + link["pivot"])
		state["joint"] = joint
		link_states.append(state)
		joints.append(joint)
	energy.setup(bodies)
	for body in bodies:
		for entry in body.get_meta("runtime_parts", {}).values():
			if not entry.get("logic", {}).is_empty():
				automation.configured = true
	return true

func apply_input(throttle: float, steer: float, braking: bool, delta: float = 1.0 / 60.0) -> void:
	for body in bodies:
		Surface.update(body)
	step_energy(throttle if not braking else 0.0, delta, braking)
	Factory.apply_input(driver, effective_throttle, steer, effective_braking,transmission.multiplier,delta)
	for body in bodies:
		if body != driver:
			Factory.apply_input(body, 0, 0, effective_braking,1.0,delta)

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
		GameAudio.emit_at(self,"break",body.to_global(parts[id]["center"]),0.8)
		detach_parts(body, disconnected_after(body, id))
	else:
		Factory.refresh(body, damage,false)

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
	fragment.set_meta("part_id",entry["id"])
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Catalog.collision_size(entry["kind"])
	shape.shape = box
	fragment.add_child(shape)
	var mesh := Visuals.part(entry["kind"],entry.get("paint",0))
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
	GameAudio.emit_at(self,"release" if manual else "break",link["a"].to_global(link["pivot"]),0.7)
	var joint: Joint3D = link["joint"]
	if is_instance_valid(joint):
		joints.erase(joint)
		remove_child(joint)
		joint.queue_free()
	link["joint"] = null
	link["broken"] = true
	link["manual"] = manual

func toggle_hitch() -> bool:
	for link in link_states:
		if link["type"] == "hitch" and not link["broken"]:
			break_link(link, true)
			return true
	for link in link_states:
		if link["type"] != "hitch" or not link["manual"] or damage.ratio(link["part_a"]) <= 0 or damage.ratio(link["part_b"]) <= 0:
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
	# Keep the calibrated velocity-loss window rather than halving the
	# effective damage threshold or doubling collision damage at 120 Hz.
	impact_elapsed+=delta
	var sample_impact:=impact_elapsed+0.000001>=IMPACT_WINDOW
	if sample_impact:
		impact_elapsed=maxf(0.0,impact_elapsed-IMPACT_WINDOW)
	for body in bodies:
		impact_cooldown[body] = maxf(0.0, float(impact_cooldown[body]) - delta)
		if not sample_impact:
			continue
		var previous: Vector3 = prior_velocity[body]
		var change := previous - body.linear_velocity
		prior_velocity[body] = body.linear_velocity
		if change.length() > 7.0 and impact_cooldown[body] <= 0 and body.get_contact_count() > 0:
			var point := body.to_global(body.center_of_mass) + change.normalized() * 3.0
			var id := nearest_part(body, point)
			if id >= 0:
				hit_part(body, id, (change.length() - 7.0) * 9.0)
			GameAudio.emit_at(self,"impact",point,clampf(change.length()/15.0,0.25,1.0))
			impact_cooldown[body] = 0.4
	for link in link_states:
		if link["broken"]:
			continue
		var a: VehicleBody3D = link["a"]
		var b: VehicleBody3D = link["b"]
		var pivot: Vector3 = link["pivot"]
		var displacement := b.to_global(pivot) - a.to_global(pivot)
		if link["type"] == "piston":
			var axis: Vector3 = a.global_basis * link["basis"].z
			displacement -= axis * displacement.dot(axis)
		if displacement.length() > 1.5:
			break_link(link, false)

func combat_disabled() -> bool:
	return driver.get_meta("runtime_index",{}).get("cab",{}).is_empty()

func step_energy(throttle: float, delta: float, braking: bool = false) -> void:
	energy.set_logic_switches(automation.switch_commands(self))
	energy.begin_tick(bodies, damage, delta)
	automation.tick(self, delta)
	var command: Vector2 = automation.drive_command(self, throttle, braking)
	effective_throttle = command.x
	effective_braking = command.y > 0.5
	effective_throttle=transmission.step(effective_throttle,driver.linear_velocity.dot(driver.global_basis.z.normalized()),delta,effective_braking)
	if transmission.direction_blocked:
		effective_braking=true
	for body in bodies:
		var index: Dictionary=body.get_meta("runtime_index",{})
		var power := 0.0
		for entry in index["motors"]:
			var id: int=entry["id"]
			var spec: Dictionary = Catalog.TYPES[entry["kind"]]
			if spec.get("electric",false) and spec.has("power"):
				var demand := float(spec["draw"]) * absf(effective_throttle) * delta
				var fraction: float = energy.consume(id, demand)
				power += float(spec["power"]) * damage.ratio(id) * fraction
			elif not spec.get("electric", false):
				power += float(spec.get("power", 0.0)) * damage.ratio(id)
		for entry in index["lamps"]:
			var id: int=entry["id"]
			var fraction: float = energy.consume(id, float(Catalog.TYPES["lamp"]["draw"]) * delta) if automation.lamp_enabled(entry) else 0.0
			var visual: Node3D = entry["visual"]
			if visual.has_node("LampGlow"):
				var glow: MeshInstance3D = visual.get_node("LampGlow")
				var mat: StandardMaterial3D = glow.material_override
				if mat.emission_enabled!=(fraction>0.01):
					mat.emission_enabled=fraction>0.01
				if not is_equal_approx(mat.emission_energy_multiplier,fraction*1.8):
					mat.emission_energy_multiplier=fraction*1.8
		var actual_power:=0.0 if body==driver and combat_disabled() else power
		if float(body.get_meta("drive_power",0.0))!=actual_power:
			body.set_meta("drive_power",actual_power)
	step_actuators(delta)
	if equipment_tick.is_valid():
		equipment_tick.call(delta)
	energy.end_tick()

func make_joint(link: Dictionary, position: Vector3) -> Joint3D:
	var joint: Joint3D
	var orientation: Basis = link["basis"]
	var joint_basis := Basis.IDENTITY
	if link["type"] == "servo":
		var hinge := HingeJoint3D.new()
		hinge.set_flag(HingeJoint3D.FLAG_USE_LIMIT, true)
		hinge.set_param(HingeJoint3D.PARAM_LIMIT_LOWER,-float(link["profile"]["limit"]))
		hinge.set_param(HingeJoint3D.PARAM_LIMIT_UPPER,float(link["profile"]["limit"]))
		joint_basis = Basis(orientation.x, -orientation.z, orientation.y)
		joint = hinge
	elif link["type"] == "piston":
		var slider := SliderJoint3D.new()
		var limit: float=link["profile"]["limit"]
		slider.set_param(SliderJoint3D.PARAM_LINEAR_LIMIT_LOWER,-0.05 if link["profile"]["custom_range"] else -limit-0.25)
		slider.set_param(SliderJoint3D.PARAM_LINEAR_LIMIT_UPPER,limit+(0.05 if link["profile"]["custom_range"] else 0.25))
		slider.set_param(SliderJoint3D.PARAM_ANGULAR_LIMIT_LOWER, 0.0)
		slider.set_param(SliderJoint3D.PARAM_ANGULAR_LIMIT_UPPER, 0.0)
		joint_basis = Basis(orientation.z, orientation.y, -orientation.x)
		joint = slider
	else:
		joint = PinJoint3D.new()
	joint.transform = Transform3D(joint_basis, position)
	add_child(joint)
	joint.exclude_nodes_from_collision = true
	joint.node_a = joint.get_path_to(link["a"])
	joint.node_b = joint.get_path_to(link["b"])
	return joint

func actuators() -> Array[Dictionary]:
	var result: Array[Dictionary] = []
	for link in link_states:
		if link["type"] != "hitch":
			result.append(link)
	return result

func select_actuator(direction: int) -> void:
	var count := actuators().size()
	if count > 0:
		actuator_index = posmod(actuator_index + direction, count)

func adjust_actuator(direction: int) -> void:
	var list := actuators()
	if list.is_empty():
		return
	var link: Dictionary = list[actuator_index]
	if link["broken"]:
		return
	var limit: float=link["profile"]["limit"]
	if link["type"] == "servo":
		link["target"]=clampf(float(link["target"])+direction*PI/12.0,-limit,limit)
	else:
		link["target"]=clampf(float(link["target"])+direction*0.25,0.0,limit)

func actuator_summary() -> String:
	var list := actuators()
	if list.is_empty():
		return ""
	var link: Dictionary = list[actuator_index]
	if link["type"] == "servo":
		return "%d/%d: %.0f/%.0f°" % [actuator_index + 1, list.size(), rad_to_deg(link["position"]), rad_to_deg(link["target"])]
	return "%d/%d: %.2f/%.2f m" % [actuator_index + 1, list.size(), link["position"], link["target"]]

func step_actuators(delta: float) -> void:
	for link in link_states:
		if link["broken"] or link["type"] == "hitch":
			continue
		var a: VehicleBody3D = link["a"]
		var b: VehicleBody3D = link["b"]
		var orientation: Basis = link["basis"]
		var pivot: Vector3 = link["pivot"]
		var pa := a.to_global(pivot)
		var pb := b.to_global(pivot)
		var spec: Dictionary = Catalog.TYPES[damage.kinds[link["part_a"]]]
		var axis: Vector3
		var error: float
		if link["type"] == "servo":
			axis = (a.global_basis * orientation.y).normalized()
			var reference := (a.global_basis * orientation.x).normalized()
			var moving := (b.global_basis * orientation.x).normalized()
			link["position"] = reference.signed_angle_to(moving, axis)
			error = float(link["target"]) - float(link["position"])
		else:
			axis = (a.global_basis * orientation.z).normalized()
			link["position"] = (pb - pa).dot(axis)
			error = float(link["target"]) - float(link["position"])
		var profile: Dictionary=link["profile"]
		var speed: float=profile["speed"]
		var strength: float=profile["force"]
		var demand := float(spec["draw"]) * delta * clampf(absf(error) * 3.0, 0.0, 1.0)*strength/float(spec.get("actuator_force",1.0))*speed/float(spec.get("actuator_speed",1.0))
		var fraction: float = energy.consume(link["part_a"], demand) if demand > 0.00001 else 0.0
		fraction *= damage.ratio(link["part_a"])
		link["powered"] = fraction
		if link["type"] == "servo":
			var hinge: HingeJoint3D = link["joint"]
			hinge.set_flag(HingeJoint3D.FLAG_ENABLE_MOTOR, fraction > 0.01)
			hinge.set_param(HingeJoint3D.PARAM_MOTOR_TARGET_VELOCITY, clampf(error*5.0,-1.8*speed,1.8*speed))
			hinge.set_param(HingeJoint3D.PARAM_MOTOR_MAX_IMPULSE, 35.0*fraction*strength)
		elif fraction > 0.01:
			var velocity := (b.linear_velocity - a.linear_velocity).dot(axis)
			var effort:=error*1800.0*speed-velocity*220.0
			var force := axis * clampf(effort,-1800.0*strength,1800.0*strength)*fraction
			a.apply_force(-force, pa - a.global_position)
			b.apply_force(force, pb - b.global_position)

func switch_ids() -> Array[int]:
	var ids: Array[int] = []
	for body in bodies:
		for entry in body.get_meta("runtime_index",{}).get("switches",[]):
			ids.append(int(entry["id"]))
	ids.sort()
	return ids

func select_switch() -> void:
	var count := switch_ids().size()
	if count > 0:
		switch_index = (switch_index + 1) % count

func toggle_selected_switch() -> void:
	var ids := switch_ids()
	if ids.is_empty():
		return
	switch_index = posmod(switch_index, ids.size())
	var id := ids[switch_index]
	energy.set_switch(id, not bool(energy.switch_states[id]))

func switch_summary() -> String:
	var ids := switch_ids()
	if ids.is_empty():
		return ""
	switch_index = posmod(switch_index, ids.size())
	var id := ids[switch_index]
	return "%d/%d: %s" % [switch_index + 1, ids.size(), "1" if energy.switch_closed(id) else "0"]

func shift_gear(direction: int) -> bool:
	return not combat_disabled() and transmission.shift(direction)
