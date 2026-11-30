extends RefCounted

const SPECS := {
	"race_circuit":{"name":"Circuit race","limit":180.0,"gold":1,"silver":2},
	"race_sprint":{"name":"Sprint race","limit":120.0,"gold":1,"silver":2},
	"battle":{"name":"Range","limit":600.0,"gold":30.0,"silver":60.0},
	"arena":{"name":"Battle","limit":600.0,"gold":60.0,"silver":120.0},
	"cargo":{"name":"Delivery","limit":600.0,"gold":45.0,"silver":90.0},
	"freight":{"name":"Freight","limit":600.0,"gold":90.0,"silver":180.0},
	"convoy":{"name":"Convoy","limit":360.0,"gold":150.0,"silver":240.0}
}
static func medal(id: String, elapsed: float, integrity: float, place: int = 0) -> int:
	if not SPECS.has(id) or not is_finite(elapsed) or elapsed <= 0 or elapsed > SPECS[id]["limit"] or not is_finite(integrity) or integrity <= 0 or integrity > 1:
		return 0
	if id.begins_with("race_"):
		return 4-place if place >= 1 and place <= 3 else 0
	var spec: Dictionary = SPECS[id]
	if elapsed <= float(spec["gold"]) and integrity >= 0.85:
		return 3
	if elapsed <= float(spec["silver"]) and integrity >= 0.65:
		return 2
	return 1
