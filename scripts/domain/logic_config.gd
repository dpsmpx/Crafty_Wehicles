extends RefCounted
const Catalog = preload("res://scripts/domain/catalog.gd")
const CHANNELS := 16
static func supported(kind: String) -> bool:
	return Catalog.TYPES[kind].has("logic") or Catalog.TYPES[kind].has("actuator") or kind in [ "lamp", "switch", "gripper", "winch", "cab"]
static func defaults() -> Dictionary:
	return {"a": 0, "b": 0, "out": 0, "threshold": 0.5}
static func normalize(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	for key in ["a", "b", "out"]:
		var v: Variant = value.get(key, 0)
		if not (v is int or v is float) or not is_finite(float(v)) or float(v) != floorf(float(v)) or v < 0 or v > CHANNELS:
			return {}
	var threshold: Variant = value.get("threshold", 0.5)
	if not (threshold is int or threshold is float) or not is_finite(float(threshold)) or threshold < 0.0 or threshold > 1.0:
		return {}
	return {"a": int(value.get("a", 0)), "b": int(value.get("b", 0)), "out": int(value.get("out", 0)), "threshold": float(threshold)}
