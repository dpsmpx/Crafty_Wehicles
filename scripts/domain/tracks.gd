extends RefCounted

const TRACKS := {
	"circuit": {"name":"Circuit", "mode":"race", "gold":35.0, "silver":60.0, "limit":180.0, "radius":3.5,
		"points":[Vector3(0,0,14),Vector3(12,0,27),Vector3(29,0,27),Vector3(36,0,9),Vector3(30,0,-13),Vector3(12,0,-20),Vector3(0,0,-7),Vector3(0,0,0)]},
	"sprint": {"name":"Sprint", "mode":"race", "gold":22.0, "silver":40.0, "limit":120.0, "radius":3.5,
		"points":[Vector3(0,0,12),Vector3(8,0,24),Vector3(-8,0,38),Vector3(0,0,53),Vector3(0,0,68)]},
	"quarry": {"name":"Quarry", "mode":"trial", "gold":55.0, "silver":95.0, "limit":240.0, "radius":3.7,
		"points":[Vector3(0,0,11),Vector3(0,0,23),Vector3(10,0,34),Vector3(10,0,47),Vector3(0,0,61)]},
	"marsh": {"name":"Marsh", "mode":"trial", "gold":65.0, "silver":110.0, "limit":260.0, "radius":3.7,
		"points":[Vector3(0,0,14),Vector3(0,0,28),Vector3(12,0,40),Vector3(12,0,55),Vector3(0,0,70)]}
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
