extends RefCounted

const TRACKS := {
	"circuit": {"name":"Circuit", "mode":"race", "gold":35.0, "silver":60.0, "limit":180.0, "radius":3.5,
		"points":[Vector3(0,0,14),Vector3(12,0,27),Vector3(29,0,27),Vector3(36,0,9),Vector3(30,0,-13),Vector3(12,0,-20),Vector3(0,0,-7),Vector3(0,0,0)]},
	"sprint": {"name":"Sprint", "mode":"race", "gold":22.0, "silver":40.0, "limit":120.0, "radius":3.5,
		"points":[Vector3(0,0,12),Vector3(8,0,24),Vector3(-8,0,38),Vector3(0,0,53),Vector3(0,0,68)]},
	"quarry": {"name":"Quarry", "mode":"trial", "gold":55.0, "silver":95.0, "limit":240.0, "radius":3.7,
		"points":[Vector3(0,0,11),Vector3(0,0,23),Vector3(10,0,34),Vector3(10,0,47),Vector3(0,0,61)]},
	"marsh": {"name":"Marsh", "mode":"trial", "gold":65.0, "silver":110.0, "limit":260.0, "radius":3.7,
		"points":[Vector3(0,0,14),Vector3(0,0,28),Vector3(12,0,40),Vector3(12,0,55),Vector3(0,0,70)]},
	"ice_slalom": {"name":"Ice slalom","mode":"trial","gold":65.0,"silver":110.0,"limit":250.0,"radius":3.0,
		"description":"Low-grip turns, staggered barriers and a controlled finish.",
		"points":[Vector3(0,0,12),Vector3(-6,0,22),Vector3(6,0,34),Vector3(-6,0,46),Vector3(0,0,60),Vector3(0,0,70)],
		"gates":{5:{"radius":2.5,"max_speed":0.8,"hold":2.0}}},
	"ridge_bridge": {"name":"Ridge bridge","mode":"trial","gold":70.0,"silver":120.0,"limit":260.0,"radius":3.0,
		"description":"Climb a narrow elevated bridge and descend safely.",
		"points":[Vector3(0,0,10),Vector3(0,0,20),Vector3(0,0,31),Vector3(0,0,39),Vector3(0,0,50),Vector3(0,0,64)],
		"gates":{2:{"radius":2.5,"min_y":2.3,"marker_y":2.0},3:{"radius":2.5,"min_y":2.3,"marker_y":2.0}}},
	"precision_yard": {"name":"Precision yard","mode":"trial","gold":85.0,"silver":145.0,"limit":300.0,"radius":2.8,
		"description":"Tight turns and two stationary docking checks.",
		"points":[Vector3(0,0,12),Vector3(10,0,22),Vector3(10,0,34),Vector3(-10,0,34),Vector3(-10,0,48),Vector3(0,0,60)],
		"gates":{2:{"radius":2.2,"max_speed":0.6,"hold":2.0},5:{"radius":2.0,"max_speed":0.6,"hold":3.0}}},
	"freight_terminal":{"name":"Freight terminal","mode":"trial","gold":100.0,"silver":160.0,"limit":320.0,"radius":3.2,
		"description":"Dock facing the loading bay, turn around and park facing the exit.",
		"points":[Vector3(0,0,12),Vector3(10,0,24),Vector3(10,0,38),Vector3(0,0,50),Vector3(-10,0,38),Vector3(-10,0,22)],
		"gates":{2:{"radius":2.5,"max_speed":0.65,"hold":2.0,"heading":Vector3.BACK,"heading_deg":20.0,"upright_deg":30.0},5:{"radius":2.5,"max_speed":0.65,"hold":3.0,"heading":Vector3.FORWARD,"heading_deg":20.0,"upright_deg":30.0}}},
	"hill_proving_ground":{"name":"Hill proving ground","mode":"trial","gold":95.0,"silver":165.0,"limit":320.0,"radius":3.3,
		"description":"Cross a gravel climb, hold on the summit and descend through rough terrain.",
		"points":[Vector3(0,0,10),Vector3(0,0,22),Vector3(0,0,35),Vector3(0,0,49),Vector3(8,0,63),Vector3(-6,0,76)],
		"gates":{2:{"radius":2.8,"min_y":3.0,"marker_y":3.0,"max_speed":0.75,"hold":2.0,"upright_deg":25.0},3:{"radius":3.0,"upright_deg":45.0},5:{"radius":2.8,"max_speed":0.8,"hold":2.0,"upright_deg":30.0}}}
}
static func valid(id: String) -> bool:
	return TRACKS.has(id)
static func medal(id: String, elapsed: float, integrity: float) -> int:
	if not valid(id) or not is_finite(elapsed) or elapsed <= 0 or not is_finite(integrity) or integrity < 0.0 or integrity > 1.0:
		return 0
	var spec: Dictionary = TRACKS[id]
	if elapsed > spec["limit"] or (spec["mode"] == "trial" and integrity < 0.45):
		return 0
	if elapsed <= spec["gold"] and integrity >= (0.85 if spec["mode"] == "trial" else 0.0):
		return 3
	if elapsed <= spec["silver"] and integrity >= (0.65 if spec["mode"] == "trial" else 0.0):
		return 2
	return 1

static func gate(id: String,index: int) -> Dictionary:
	return TRACKS[id].get("gates",{}).get(index,{})
