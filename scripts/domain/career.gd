extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const PATH := "user://career_results.cfg"
const TIERS := {
	"block":0,"cab":0,"motor":0,"wheel_drive":0,"wheel_steer":0,"wheel_free":0,
	"beam_2":0,"beam_3":1,"platform":1,"pillar":1,"cargo":1,"armor":1,
	"coupler":2,"trailer_hitch":2,"armor_long":2,"pulse":2,
	"battery":3,"generator":3,"wire":3,"switch":3,"electric_motor":3,"lamp":3,
	"rapid":4,"heavy_pulse":4,"turret":4,"servo":4,"piston":4,"actuator_head":4,
	"gripper":5,"winch":5,
	"sensor_distance":6,"sensor_speed":6,"sensor_tilt":6,"sensor_position":6,
	"logic_and":7,"logic_or":7,"logic_not":7,"logic_compare":7,"logic_timer":7,"logic_input":7,
	"light_block":1,"reinforced_block":3,"beam_5":2,"crossbeam_3":1,"motor_light":1,"motor_heavy":3,"wheel_offroad_drive":2,"wheel_offroad_steer":2,"wheel_offroad_free":2,
	"logic_xor":7,"logic_nand":7,"logic_nor":7,"logic_add":7,"logic_subtract":7,"logic_multiply":7,"logic_min":7,"logic_max":7,"logic_latch":7,"logic_edge":7,"logic_constant":7,"sensor_charge":6,"battery_light":3,"battery_large":5,"generator_heavy":5,"electric_motor_light":3,"electric_motor_heavy":5,"servo_heavy":6,"piston_long":6
}
static func required(kind: String) -> int:
	return int(TIERS.get(kind, 999))

static func available(kind: String, stars: int, career: bool) -> bool:
	return Catalog.TYPES.has(kind) and (not career or stars >= required(kind))

static func locked_part(model, stars: int, career: bool) -> String:
	for part in model.parts.values():
		if not available(part["kind"], stars, career):
			return part["kind"]
	return ""

static func unlocked_count(stars: int) -> int:
	var total := 0
	for kind in Catalog.TYPES:
		if available(kind,stars,true):
			total += 1
	return total

static func track_requirement(id: String) -> int:
	return int({"circuit":0,"sprint":1,"quarry":2,"marsh":4,"ice_slalom":4,"ridge_bridge":5,"precision_yard":6,"freight_terminal":7,"hill_proving_ground":8}.get(id,999))
