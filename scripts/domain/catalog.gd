extends RefCounted

# Stable IDs; new types are added, not inferred from their appearance.
const TYPES = {
	"block": {"mass": 22.0, "color": Color(0.23, 0.53, 0.65), "name": "Block"},
	"cab": {"mass": 35.0, "color": Color(0.95, 0.68, 0.22), "name": "Cab"},
	"motor": {"mass": 45.0, "color": Color(0.67, 0.32, 0.19), "power": 650.0, "name": "Motor"},
	"wheel_drive": {"mass": 9.0, "color": Color(0.12, 0.15, 0.18), "wheel": true, "drive": true, "name": "Drive wheel"},
	"wheel_steer": {"mass": 9.0, "color": Color(0.16, 0.19, 0.22), "wheel": true, "steer": true, "name": "Steer wheel"},
	"wheel_free": {"mass": 9.0, "color": Color(0.2, 0.22, 0.25), "wheel": true, "name": "Free wheel"},
	"armor": {"mass": 65.0, "color": Color(0.37, 0.43, 0.38), "armor": 100, "name": "Armor"},
	"pulse": {"mass": 28.0, "color": Color(0.53, 0.28, 0.67), "weapon": true, "damage": 25, "cooldown": 0.45, "range": 45.0, "magazine": 8, "reserve": 40, "reload": 1.6, "name": "Pulse"},
	"cargo": {"mass": 100.0, "color": Color(0.83, 0.55, 0.20), "cargo": true, "name": "Cargo"},
	"coupler": {"mass": 16.0, "color": Color(0.53, 0.58, 0.61), "coupler": true, "name": "Coupler"},
	"beam_2": {"mass": 40.0, "color": Color(0.24, 0.50, 0.60), "size": Vector3i(1, 1, 2), "name": "Beam 2"},
	"beam_3": {"mass": 57.0, "color": Color(0.24, 0.50, 0.60), "size": Vector3i(1, 1, 3), "name": "Beam 3"},
	"platform": {"mass": 72.0, "color": Color(0.40, 0.48, 0.52), "size": Vector3i(3, 1, 2), "name": "Platform"},
	"pillar": {"mass": 36.0, "color": Color(0.35, 0.56, 0.63), "size": Vector3i(1, 2, 1), "name": "Pillar"},
	"armor_long": {"mass": 110.0, "color": Color(0.37, 0.43, 0.38), "armor": 180, "size": Vector3i(1, 1, 2), "name": "Long armor"},
	"trailer_hitch": {"mass": 18.0, "color": Color(0.65, 0.48, 0.24), "coupler": true, "name": "Trailer hitch"},
	"rapid": {"mass": 22.0, "color": Color(0.27, 0.46, 0.56), "weapon": true, "damage": 9, "cooldown": 0.15, "range": 32.0, "magazine": 18, "reserve": 72, "reload": 1.8, "name": "Rapid"},
	"heavy_pulse": {"mass": 65.0, "color": Color(0.56, 0.25, 0.34), "weapon": true, "damage": 55, "cooldown": 1.2, "range": 55.0, "magazine": 3, "reserve": 15, "reload": 2.5, "name": "Heavy pulse"},
	"turret": {"mass": 48.0, "color": Color(0.48, 0.35, 0.63), "weapon": true, "turret": true, "damage": 18, "cooldown": 0.55, "range": 40.0, "magazine": 10, "reserve": 40, "reload": 1.7, "name": "Turret"},
	"battery": {"mass": 32.0, "color": Color(0.24,0.64,0.40), "electric": true, "capacity": 120.0, "name": "Battery"},
	"generator": {"mass": 38.0, "color": Color(0.68,0.50,0.22), "electric": true, "generation": 12.0, "name": "Generator"},
	"wire": {"mass": 4.0, "color": Color(0.78,0.39,0.18), "electric": true, "name": "Wire"},
	"switch": {"mass": 8.0, "color": Color(0.35,0.42,0.48), "electric": true, "name": "Switch"},
	"electric_motor": {"mass": 34.0, "color": Color(0.21,0.56,0.62), "electric": true, "power": 850.0, "draw": 20.0, "name": "Electric motor"},
	"lamp": {"mass": 6.0, "color": Color(0.72,0.69,0.39), "electric": true, "draw": 2.0, "name": "Lamp"},
	"servo": {"mass": 42.0, "color": Color(0.35,0.53,0.70), "electric": true, "draw": 8.0, "actuator": "servo", "name": "Servo"},
	"piston": {"mass": 45.0, "color": Color(0.46,0.58,0.68), "electric": true, "draw": 10.0, "actuator": "piston", "name": "Piston"},
	"actuator_head": {"mass": 18.0, "color": Color(0.57,0.65,0.68), "name": "Actuator head"},
	"gripper": {"mass": 24.0, "color": Color(0.66,0.52,0.30), "electric": true, "equipment": "gripper", "draw": 6.0, "name": "Gripper"},
	"winch": {"mass": 28.0, "color": Color(0.45,0.52,0.58), "electric": true, "equipment": "winch", "draw": 9.0, "name": "Winch"},
	"sensor_distance": {"mass": 5.0, "color": Color(0.28,0.65,0.69), "electric": true, "logic": "distance", "draw": 0.5, "name": "Distance sensor"},
	"sensor_speed": {"mass": 5.0, "color": Color(0.28,0.65,0.69), "electric": true, "logic": "speed", "draw": 0.5, "name": "Speed sensor"},
	"sensor_tilt": {"mass": 5.0, "color": Color(0.28,0.65,0.69), "electric": true, "logic": "tilt", "draw": 0.5, "name": "Tilt sensor"},
	"sensor_position": {"mass": 5.0, "color": Color(0.28,0.65,0.69), "electric": true, "logic": "position", "draw": 0.5, "name": "Position sensor"},
	"logic_and": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "and", "draw": 0.5, "name": "AND gate"},
	"logic_or": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "or", "draw": 0.5, "name": "OR gate"},
	"logic_not": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "not", "draw": 0.5, "name": "NOT gate"},
	"logic_compare": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "compare", "draw": 0.5, "name": "Comparator"},
	"logic_timer": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "timer", "draw": 0.5, "name": "Timer"},
	"logic_input": {"mass": 5.0, "color": Color(0.46,0.40,0.68), "electric": true, "logic": "input", "draw": 0.5, "name": "Input controller"},
	"light_block":{"mass":12.0,"durability":45.0,"color":Color(0.63,0.72,0.74),"name":"Light block"},
	"reinforced_block":{"mass":38.0,"durability":125.0,"color":Color(0.30,0.37,0.42),"name":"Reinforced block"},
	"beam_5":{"mass":89.0,"size":Vector3i(1,1,5),"color":Color(0.24,0.50,0.60),"name":"Beam 5"},
	"crossbeam_3":{"mass":52.0,"size":Vector3i(3,1,1),"color":Color(0.32,0.53,0.58),"name":"Crossbeam 3"},
	"motor_light":{"mass":26.0,"power":420.0,"color":Color(0.72,0.43,0.24),"name":"Light motor"},
	"motor_heavy":{"mass":85.0,"power":1250.0,"color":Color(0.53,0.24,0.15),"name":"Heavy motor"},
	"wheel_offroad_drive":{"mass":15.0,"wheel":true,"drive":true,"offroad":true,"color":Color(0.18,0.18,0.15),"name":"Off-road drive wheel"},
	"wheel_offroad_steer":{"mass":15.0,"wheel":true,"steer":true,"offroad":true,"color":Color(0.18,0.18,0.15),"name":"Off-road steering wheel"},
	"wheel_offroad_free":{"mass":15.0,"wheel":true,"offroad":true,"color":Color(0.18,0.18,0.15),"name":"Off-road free wheel"},
	"logic_xor":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"xor","draw":0.5,"name":"XOR gate"},
	"logic_nand":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"nand","draw":0.5,"name":"NAND gate"},
	"logic_nor":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"nor","draw":0.5,"name":"NOR gate"},
	"logic_add":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"add","draw":0.5,"name":"Signal addition"},
	"logic_subtract":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"subtract","draw":0.5,"name":"Signal subtraction"},
	"logic_multiply":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"multiply","draw":0.5,"name":"Signal multiplication"},
	"logic_min":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"min","draw":0.5,"name":"Signal minimum"},
	"logic_max":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"max","draw":0.5,"name":"Signal maximum"},
	"logic_latch":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"latch","draw":0.5,"name":"Set/reset latch"},
	"logic_edge":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"edge","draw":0.5,"name":"Rising edge detector"},
	"logic_constant":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"constant","draw":0.5,"name":"Constant signal"},
	"sensor_charge":{"mass":5.0,"color":Color(0.46,0.40,0.68),"electric":true,"logic":"charge","draw":0.5,"name":"Charge sensor"},
	"battery_light":{"mass":16.0,"capacity":50.0,"color":Color(0.35,0.70,0.48),"electric":true,"name":"Light battery"},
	"battery_large":{"mass":65.0,"capacity":300.0,"color":Color(0.19,0.49,0.31),"electric":true,"name":"Large battery"},
	"generator_heavy":{"mass":80.0,"generation":32.0,"color":Color(0.62,0.44,0.20),"electric":true,"name":"Heavy generator"},
	"electric_motor_light":{"mass":20.0,"power":450.0,"draw":9.0,"color":Color(0.38,0.62,0.66),"electric":true,"name":"Light electric motor"},
	"electric_motor_heavy":{"mass":70.0,"power":1500.0,"draw":40.0,"color":Color(0.18,0.44,0.52),"electric":true,"name":"Heavy electric motor"},
	"servo_heavy":{"mass":72.0,"color":Color(0.27,0.40,0.65),"electric":true,"draw":16.0,"actuator":"servo","actuator_force":1.8,"actuator_speed":0.8,"name":"Heavy servo"},
	"piston_long":{"mass":65.0,"color":Color(0.37,0.55,0.63),"electric":true,"draw":16.0,"actuator":"piston","actuator_range":1.5,"actuator_force":1.25,"name":"Long-stroke piston"}
}

static func is_wheel(kind: String) -> bool:
	return TYPES.has(kind) and TYPES[kind].get("wheel", false)

# Local X is centered (odd widths); local Y/Z extend from the anchor.
# This makes reflection across X exact for all current footprints.
static func size_of(kind: String) -> Vector3i:
	return TYPES[kind].get("size", Vector3i.ONE)

static func offsets(kind: String) -> Array[Vector3i]:
	var size := size_of(kind)
	var result: Array[Vector3i] = []
	var half_width := (size.x - 1) >> 1
	for x in range(-half_width, half_width + 1):
		for y in range(size.y):
			for z in range(size.z):
				result.append(Vector3i(x, y, z))
	return result

static func local_center(kind: String) -> Vector3:
	var size := size_of(kind)
	return Vector3(0, (size.y - 1) * 0.5, (size.z - 1) * 0.5)

static func collision_size(kind: String) -> Vector3:
	var size := Vector3(size_of(kind))
	return size - Vector3(0.04, 0.30, 0.04)

static func durability(kind: String) -> float:
	var spec: Dictionary = TYPES[kind]
	if spec.has("durability"):
		return float(spec["durability"])
	if spec.get("armor", 0) > 0:
		return float(spec["armor"]) + 80.0
	if spec.get("cargo", false):
		return 60.0
	if spec.get("wheel", false):
		return 65.0
	if spec.get("coupler", false):
		return 100.0
	if kind == "cab":
		return 140.0
	return maxf(60.0, float(spec["mass"]) * 1.5)

static func damage_multiplier(kind: String) -> float:
	return 0.55 if TYPES[kind].get("armor", 0) > 0 else 1.0

static func wheel_profile(kind: String) -> Dictionary:
	if not is_wheel(kind):
		return {}
	var offroad: bool=TYPES[kind].get("offroad",false)
	return {"radius":0.49,"rest":0.38 if offroad else 0.30,"travel":0.34 if offroad else 0.24,"stiffness":23.0 if offroad else 30.0,"max_force":9000.0 if offroad else 8000.0,"compression":0.95 if offroad else 0.85,"relaxation":1.0 if offroad else 0.88}

static func surface_grip(kind: String,surface: String,base: float) -> float:
	if not TYPES[kind].get("offroad",false):
		return base
	return base*float({"asphalt":0.88,"grass":1.12,"gravel":1.18,"mud":1.35,"ice":1.0}.get(surface,1.0))
