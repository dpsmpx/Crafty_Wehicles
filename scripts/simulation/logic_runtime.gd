extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const ActuatorConfig=preload("res://scripts/domain/actuator_config.gd")
const SignalOps=preload("res://scripts/domain/signal_ops.gd")
const Config = preload("res://scripts/domain/logic_config.gd")
var enabled := true
var drive_enabled := false
var channels: Dictionary = {}
var manual: Dictionary = {}
var timers: Dictionary = {}
var memory: Dictionary={}
var energized: Dictionary={}
var configured_signatures: Dictionary={}
var sensor_cache: Dictionary = {}
var sensor_clock := 0.0
var configured := false

func toggle_input(channel: int) -> void:
	if channel >= 1 and channel <= Config.CHANNELS:
		manual[channel] = 0.0 if manual.get(channel, 0.0) > 0.5 else 1.0

func read(channel: int) -> float:
	return float(channels.get(channel, 0.0)) if channel > 0 else 0.0

func sample_distance(body: VehicleBody3D, entry: Dictionary, assembly) -> float:
	var facing := Orientation.basis(entry["yaw"]).z
	var origin := body.to_global(Vector3(entry["cell"]) + facing * 0.55)
	var end := origin + body.global_basis * facing * 10.0
	var query := PhysicsRayQueryParameters3D.create(origin, end)
	var exclude: Array[RID] = []
	for own in assembly.bodies:
		exclude.append(own.get_rid())
	query.exclude = exclude
	var hit := body.get_world_3d().direct_space_state.intersect_ray(query)
	return 0.0 if hit.is_empty() else clampf(1.0 - origin.distance_to(hit["position"]) / 10.0, 0.0, 1.0)

func position_signal(channel: int, assembly) -> float:
	if channel == 0:
		return 0.0
	for link in assembly.actuators():
		var parts: Dictionary = link["a"].get_meta("runtime_parts", {})
		var entry: Dictionary = parts.get(link["part_a"], {})
		if not link["broken"] and int(entry.get("logic", {}).get("a", 0)) == channel:
			return clampf(absf(float(link["position"])) / float(link["profile"]["limit"]), 0.0, 1.0)
	return 0.0

func tick(assembly, delta: float) -> void:
	var next: Dictionary = {}
	var active_memory: Dictionary={}
	var active_timers: Dictionary={}
	var active_signatures: Dictionary={}
	var active_sensors: Dictionary={}
	var next_energized: Dictionary={}
	sensor_clock += delta
	var sample := sensor_clock >= 0.1
	if sample:
		sensor_clock = 0.0
	for body in assembly.bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		var ids: Array = parts.keys()
		ids.sort()
		for id in ids:
			var entry: Dictionary = parts[id]
			var config: Dictionary = entry.get("logic", {})
			if config.is_empty():
				continue
			configured = true
			var operation: String = Catalog.TYPES[entry["kind"]].get("logic", "")
			var output: int = config["out"]
			if operation.is_empty() or output == 0 or not enabled:
				continue
			var power: float = assembly.energy.consume(id, float(Catalog.TYPES[entry["kind"]]["draw"]) * delta)
			if power < 0.99:
				continue
			next_energized[id]=true
			var signature: Array=[entry["kind"],config["a"],config["b"],config["out"],config["threshold"]]
			active_signatures[id]=signature
			var same: bool=configured_signatures.get(id,[])==signature
			var a := read(config["a"])
			var b := read(config["b"])
			var value := 0.0
			match operation:
				"input":
					value = float(manual.get(config["a"], 0.0))
				"distance":
					if sample or not sensor_cache.has(id):
						sensor_cache[id] = sample_distance(body, entry, assembly)
					value = sensor_cache[id]
					active_sensors[id]=value
				"speed":
					value = clampf(body.linear_velocity.length() / 20.0, 0.0, 1.0)
				"tilt":
					value = clampf(acos(clampf(body.global_basis.y.normalized().dot(Vector3.UP), -1, 1)) / (PI / 2.0), 0.0, 1.0)
				"position":
					value = position_signal(config["a"], assembly)
				"charge":
					value=assembly.energy.circuit_storage_ratio(id)
				"timer":
					var threshold:=maxf(0.1,float(config["threshold"])*10.0)
					var age:=minf(threshold,float(timers.get(id,0.0) if same else 0.0)+delta) if a>=0.5 else 0.0
					active_timers[id]=age
					value=float(age>=threshold)
				_:
					# A rising-edge detector initializes from its current input after
					# power loss or first activation to avoid a spurious pulse.
					var prior:=float(memory.get(id,0.0)) if same and energized.has(id) else (a if operation=="edge" else 0.0)
					var result:=SignalOps.evaluate(operation,a,b,float(config["threshold"]),prior)
					value=result.x
					if operation in ["edge","latch"]:
						active_memory[id]=result.y
			next[output] = maxf(float(next.get(output, 0.0)), value)
	channels = next
	memory=active_memory
	timers=active_timers
	configured_signatures=active_signatures
	sensor_cache=active_sensors
	energized=next_energized
	if not enabled:
		return
	for link in assembly.actuators():
		var parts: Dictionary = link["a"].get_meta("runtime_parts", {})
		var entry: Dictionary = parts.get(link["part_a"], {})
		var input: int = entry.get("logic", {}).get("a", 0)
		if input > 0 and not link["broken"]:
			link["target"]=ActuatorConfig.signal_target(link["profile"],read(input))

func lamp_enabled(entry: Dictionary) -> bool:
	var channel: int = entry.get("logic", {}).get("a", 0)
	return not enabled or channel == 0 or read(channel) >= 0.5

# Switch contacts use the preceding tick's signals. Their control is a
# simplified isolated relay input, so the open contact need not power itself.
func switch_commands(assembly) -> Dictionary:
	var result: Dictionary = {}
	if not enabled:
		return result
	for body in assembly.bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		for id in parts:
			var entry: Dictionary = parts[id]
			if entry["kind"] == "switch":
				var channel: int = entry.get("logic", {}).get("a", 0)
				if channel > 0:
					result[id] = read(channel) >= 0.5
	return result

func drive_command(assembly, throttle: float, braking: bool) -> Vector2:
	if not enabled or assembly.combat_disabled():
		return Vector2(throttle, float(braking))
	for entry in assembly.driver.get_meta("runtime_parts", {}).values():
		if entry["kind"] != "cab":
			continue
		var config: Dictionary = entry.get("logic", {})
		var gas: int = config.get("a", 0)
		var brake: int = config.get("b", 0)
		# Automatic braking remains active independently of automatic traction.
		if brake > 0 and read(brake) >= 0.5:
			braking = true
		if drive_enabled and gas > 0 and absf(throttle) < 0.01 and not braking:
			throttle = read(gas)
		break
	return Vector2(0.0 if braking else throttle, float(braking))

func equipment_config(item: Dictionary) -> Dictionary:
	if not enabled:
		return {}
	var body: VehicleBody3D = item["body"]
	var parts: Dictionary = body.get_meta("runtime_parts", {})
	return parts.get(item["id"], {}).get("logic", {})
