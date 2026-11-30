extends RefCounted
const GROUPS:=4
const DEFAULT: Dictionary={"group":1,"powered":false}
# Abstract gameplay balancing; values are not real-world weapon specifications.
const HEAT: Dictionary={"pulse":0.24,"rapid":0.18,"heavy_pulse":0.48,"turret":0.26}
const COOL: Dictionary={"pulse":0.30,"rapid":0.24,"heavy_pulse":0.26,"turret":0.30}
const ENERGY: Dictionary={"pulse":5.0,"rapid":2.0,"heavy_pulse":12.0,"turret":4.0}
static func normalize(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	var g: Variant=value.get("group",1)
	var powered: Variant=value.get("powered",false)
	if not (g is int or g is float) or not is_finite(float(g)) or float(g)!=floorf(float(g)) or g<1 or g>GROUPS or not powered is bool:
		return {}
	return {"group":int(g),"powered":powered}
