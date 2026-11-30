extends Node3D

const GameAudio = preload("res://scripts/audio/game_audio.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Locale = preload("res://scripts/ui/locale.gd")
var assembly: Node3D
var crate: RigidBody3D
var equipment: Array[Dictionary] = []
var selected := 0
var active: Dictionary = {}
var joint: Generic6DOFJoint3D
var cable: MeshInstance3D
var pending_toggle := false
var pending_length := 0.0
var length := 0.0
var target_length := 0.0
var integrity := 100.0
var last_velocity := Vector3.ZERO
var cooldown := 0.0
var checkpoints: Array[Vector3] = [Vector3(4,0,12), Vector3(4,0,24), Vector3(0,0,38)]
var markers: Array[MeshInstance3D] = []
var index := 0
var elapsed := 0.0
var finished := false
var failed := false
var language := "en"
var message := ""
var release_time := 0.0
var picked_up := false
var auto_retry := 0.0
var pending_secure := false
var tool_available: Callable
var route_radius := 2.5
var final_radius := 2.5
var fragility := 8.0
var manual_only := false

func setup(owner_assembly: Node3D, options: Dictionary = {}) -> void:
	assembly = owner_assembly
	if options.has("points"):
		checkpoints.assign(options["points"])
	route_radius = float(options.get("radius",2.5))
	final_radius = float(options.get("final_radius",2.5))
	fragility = float(options.get("fragility",8.0))
	manual_only = options.get("manual_only",false)
	equipment = collect_equipment(assembly,options.get("platforms",false))
	create_crate(options)
	if options.get("register_tick",true):
		assembly.equipment_tick = step_equipment

static func collect_equipment(owner: Node3D, platforms: bool) -> Array[Dictionary]:
	var result: Array[Dictionary] = []
	for body in owner.bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		var ids: Array = parts.keys()
		ids.sort()
		for id in ids:
			var entry: Dictionary = parts[id]
			var spec: Dictionary = Catalog.TYPES[entry["kind"]]
			if spec.has("equipment"):
				result.append({"body": body, "id": id, "type": spec["equipment"], "cell": entry["cell"], "yaw": entry["yaw"]})
			elif platforms and entry["kind"] == "platform":
				result.append({"body":body,"id":id,"type":"platform","cell":entry["cell"],"yaw":entry["yaw"]})
	return result

func create_crate(options: Dictionary) -> void:
	crate = RigidBody3D.new()
	crate.mass = float(options.get("mass",80.0))
	crate.contact_monitor = true
	crate.max_contacts_reported = 6
	crate.position = options.get("spawn",Vector3(0,0.65,5))
	var shape := BoxShape3D.new()
	shape.size = Vector3(1.1,1.1,1.1)
	var collision := CollisionShape3D.new()
	collision.shape = shape
	crate.add_child(collision)
	var visual := Visuals.part("cargo")
	visual.scale = Vector3.ONE * 1.1
	crate.add_child(visual)
	add_child(crate)
	if options.has("label"):
		var label := Label3D.new()
		label.text = str(options["label"])
		label.position.y = 0.95
		label.font_size = 64
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		crate.add_child(label)
	for i in range(checkpoints.size()):
		var marker := Visuals.box(Vector3(5,0.035,5), Color(0.27,0.72,0.45) if i == 0 else Color(0.32,0.48,0.56))
		marker.position = checkpoints[i] + Vector3.UP * 0.065
		add_child(marker)
		markers.append(marker)

func select_next() -> void:
	if not equipment.is_empty():
		selected = (selected + 1) % equipment.size()

func toggle() -> void:
	pending_toggle = true

func adjust_length(direction: int) -> void:
	pending_length += clampi(direction, -1, 1) * 0.5

func alive(item: Dictionary) -> bool:
	return is_instance_valid(item.get("body")) and item["body"].get_meta("runtime_parts", {}).has(item["id"])

func anchor(item: Dictionary) -> Vector3:
	var body: VehicleBody3D = item["body"]
	var facing := Orientation.basis(item["yaw"]).z
	return body.to_global(Vector3(item["cell"]) + facing * 0.52)

func in_reach(item: Dictionary) -> bool:
	if not alive(item) or (tool_available.is_valid() and not tool_available.call(item)):
		return false
	if item["type"] == "platform":
		return platform_reach(item)
	var body: VehicleBody3D = item["body"]
	var point := anchor(item)
	var offset := crate.global_position - point
	var max_range := 2.0 if item["type"] == "gripper" else 8.0
	if offset.length() > max_range or offset.length() < 0.05:
		return false
	if item["type"] == "gripper" and (crate.linear_velocity - body.linear_velocity).length() > 2.0:
		return false
	var direction: Vector3 = body.global_basis * Orientation.basis(item["yaw"]).z
	if direction.dot(offset.normalized()) < 0.25:
		return false
	var query := PhysicsRayQueryParameters3D.create(point, crate.global_position)
	var exclusions: Array[RID] = []
	for own in assembly.bodies:
		exclusions.append(own.get_rid())
	query.exclude = exclusions
	var result := get_world_3d().direct_space_state.intersect_ray(query)
	return not result.is_empty() and result.get("collider") == crate

func connect_cargo(item: Dictionary) -> void:
	active = item
	picked_up = true
	release_time = 0.0
	var body: VehicleBody3D = item["body"]
	if item["type"] in ["gripper","platform"]:
		joint = Generic6DOFJoint3D.new()
		add_child(joint)
		joint.global_position = crate.global_position
		joint.exclude_nodes_from_collision = true
		for axis in ["x", "y", "z"]:
			joint.set("linear_limit_" + axis + "/enabled", true)
			joint.set("linear_limit_" + axis + "/lower_distance", 0.0)
			joint.set("linear_limit_" + axis + "/upper_distance", 0.0)
			joint.set("angular_limit_" + axis + "/enabled", true)
			joint.set("angular_limit_" + axis + "/lower_angle", 0.0)
			joint.set("angular_limit_" + axis + "/upper_angle", 0.0)
		joint.node_a = joint.get_path_to(body)
		joint.node_b = joint.get_path_to(crate)
	else:
		length = clampf(anchor(item).distance_to(crate.global_position), 1.5, 8.0)
		target_length = length
		cable = Visuals.box(Vector3(0.045,0.045,1), Color(0.88,0.71,0.34))
		cable.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(cable)
	GameAudio.emit_at(self,"attach",crate.global_position,0.6)
	message = "Cargo attached."

func release() -> void:
	if not active.is_empty() and is_instance_valid(crate):
		GameAudio.emit_at(self,"release",crate.global_position,0.6)
	if is_instance_valid(joint):
		remove_child(joint)
		joint.queue_free()
	joint = null
	if is_instance_valid(cable):
		remove_child(cable)
		cable.queue_free()
	cable = null
	active = {}
	release_time = 0.0
	message = "Cargo released."

func step_equipment(delta: float) -> void:
	if finished or failed:
		return
	if not active.is_empty() and not alive(active):
		release()
	if pending_secure:
		pending_secure = false
		secure_platform()
	auto_retry = maxf(0.0, auto_retry - delta)
	if not pending_toggle and not manual_only:
		apply_automation()
	if pending_toggle:
		pending_toggle = false
		if not active.is_empty():
			release()
		elif not equipment.is_empty():
			var item: Dictionary = equipment[selected]
			if not in_reach(item):
				message = "Cargo out of reach."
			else:
				var fraction: float = 1.0 if item["type"] == "platform" else assembly.energy.consume(item["id"], 1.0)
				if fraction >= 0.99:
					connect_cargo(item)
				else:
					message = "Not enough energy."
	if not active.is_empty() and active["type"] == "winch":
		target_length = clampf(target_length + pending_length, 1.5, 8.0)
		var config: Dictionary = assembly.automation.equipment_config(active)
		var length_channel: int = config.get("b", 0)
		if length_channel > 0 and not manual_only:
			target_length = lerpf(1.5, 8.0, assembly.automation.read(length_channel))
		var body: VehicleBody3D = active["body"]
		var point := anchor(active)
		var offset := crate.global_position - point
		var distance := offset.length()
		if distance > 12.0:
			release()
			message = "Cable released under overload."
		else:
			if absf(target_length - length) > 0.01:
				var fraction: float = assembly.energy.consume(active["id"], float(Catalog.TYPES["winch"]["draw"]) * delta)
				length = move_toward(length, target_length, delta * fraction * assembly.damage.ratio(active["id"]))
			if distance > length and distance > 0.01:
				var direction := offset / distance
				var speed := (crate.linear_velocity - body.linear_velocity).dot(direction)
				var tension := clampf((distance - length) * 1250.0 + speed * 160.0, 0.0, 2100.0)
				crate.apply_central_force(-direction * tension)
				body.apply_force(direction * tension, point - body.global_position)
			if is_instance_valid(cable):
				cable.global_position = point + offset * 0.5
				cable.scale.z = maxf(distance,0.01)
				if distance > 0.01:
					cable.look_at(crate.global_position, Vector3.RIGHT if absf(offset.normalized().dot(Vector3.UP)) > 0.98 else Vector3.UP)
	pending_length = 0.0

func tick(delta: float) -> void:
	if finished or failed:
		return
	elapsed += delta
	cooldown = maxf(0.0, cooldown - delta)
	var change := (crate.linear_velocity - last_velocity).length()
	last_velocity = crate.linear_velocity
	if change > 5.0 and cooldown <= 0 and crate.get_contact_count() > 0:
		integrity = maxf(0.0, integrity - (change - 5.0) * fragility)
		cooldown = 0.35
	if integrity <= 0.0 or crate.global_position.y < -10:
		release()
		failed = true
		return
	if not picked_up:
		return
	var point := crate.global_position
	var flat := Vector3(point.x,0,point.z)
	if flat.distance_to(checkpoints[index]) > (final_radius if index == checkpoints.size()-1 else route_radius):
		release_time = 0.0
		return
	if index == checkpoints.size() - 1:
		if not active.is_empty() or crate.linear_velocity.length() > 0.8 or point.y > 1.5:
			release_time = 0.0
			return
		release_time += delta
		if release_time < 1.0:
			return
	markers[index].material_override = Visuals.material(Color(0.23,0.39,0.30))
	index += 1
	GameAudio.emit_at(self,"checkpoint",crate.global_position,0.65)
	if index == checkpoints.size():
		finished = true
	else:
		markers[index].material_override = Visuals.material(Color(0.27,0.72,0.45))

func summary() -> String:
	var result := Locale.text(" | DELIVERED", language) if finished else (Locale.text(" | CARGO LOST", language) if failed else "")
	var tool := "-"
	if not equipment.is_empty():
		tool = Locale.text({"gripper":"Gripper","winch":"Winch","platform":"Platform"}[equipment[selected]["type"]], language)
	var extra := " %.1f m" % length if not active.is_empty() and active["type"] == "winch" else ""
	return Locale.text("Freight %d/%d | %d%% | %s", language) % [index, checkpoints.size(), roundi(integrity), tool] + extra + result + (" | " + Locale.text(message, language) if not message.is_empty() else "")

func apply_automation() -> void:
	if not assembly.automation.enabled:
		return
	if not active.is_empty():
		var config: Dictionary = assembly.automation.equipment_config(active)
		var channel: int = config.get("a", 0)
		if channel > 0 and assembly.automation.read(channel) < 0.5:
			release()
		return
	if auto_retry > 0.0:
		return
	for i in range(equipment.size()):
		var item: Dictionary = equipment[i]
		if not alive(item):
			continue
		var config: Dictionary = assembly.automation.equipment_config(item)
		var channel: int = config.get("a", 0)
		if channel > 0 and assembly.automation.read(channel) >= 0.5 and in_reach(item):
			selected = i
			pending_toggle = true
			auto_retry = 0.5
			return

func platform_reach(item: Dictionary) -> bool:
	var body: VehicleBody3D = item["body"]
	var rotation := Orientation.basis(item["yaw"])
	var center := Vector3(item["cell"]) + rotation * Catalog.local_center("platform")
	var local := rotation.inverse() * (body.to_local(crate.global_position) - center)
	# The crate must already be above the deck; securing never teleports it.
	return absf(local.x) <= 0.95 and absf(local.z) <= 0.55 and local.y >= 0.65 and local.y <= 1.35 and (crate.linear_velocity-body.linear_velocity).length() <= 2.0

func request_secure() -> void:
	pending_secure = true

func secure_platform() -> void:
	if not active.is_empty() and active["type"] == "platform":
		release()
		return
	for item in equipment:
		if item["type"] == "platform" and in_reach(item):
			if not active.is_empty():
				release()
			connect_cargo(item)
			message = "Cargo secured."
			return
	message = "Align cargo over a free platform."

func delivery_valid() -> bool:
	var point := crate.global_position
	return active.is_empty() and crate.linear_velocity.length() <= 0.8 and point.y <= 1.5 and point.y >= -1.0 and Vector3(point.x,0,point.z).distance_to(checkpoints[-1]) <= final_radius

func reopen_delivery() -> void:
	if finished and not delivery_valid():
		finished = false
		index = checkpoints.size()-1
		release_time = 0.0
		markers[index].material_override = Visuals.material(Color(0.27,0.72,0.45))
