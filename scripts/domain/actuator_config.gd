extends RefCounted
const Catalog=preload("res://scripts/domain/catalog.gd")
const FIELDS: Dictionary={"range":[25,100,100],"speed":[50,150,100],"force":[50,150,100],"initial":[0,100,0]}
static func defaults() -> Dictionary:
	return {"range":100,"speed":100,"force":100,"initial":0,"bipolar":false}

static func normalize(kind: String,value: Variant) -> Dictionary:
	if not Catalog.TYPES.has(kind) or not Catalog.TYPES[kind].has("actuator") or not value is Dictionary:
		return {}
	var result:=defaults()
	for key in value:
		if key=="bipolar":
			if not value[key] is bool or (value[key] and Catalog.TYPES[kind]["actuator"]!="servo"):
				return {}
			result[key]=value[key]
			continue
		if not FIELDS.has(key):
			return {}
		var v: Variant=value[key]
		var limits: Array=FIELDS[key]
		if not (v is int or v is float) or not is_finite(float(v)) or float(v)!=floorf(float(v)) or v<limits[0] or v>limits[1]:
			return {}
		result[key]=int(v)
	return result

static func profile(kind: String,config: Dictionary) -> Dictionary:
	var spec: Dictionary=Catalog.TYPES[kind]
	var angular: bool=spec["actuator"]=="servo"
	var limit: float=float(spec.get("actuator_range",PI/2.0 if angular else 1.0))*float(config.get("range",100))/100.0
	return {"limit":limit,"speed":float(spec.get("actuator_speed",1.0))*float(config.get("speed",100))/100.0,"force":float(spec.get("actuator_force",1.0))*float(config.get("force",100))/100.0,"initial":limit*float(config.get("initial",0))/100.0,"bipolar":config.get("bipolar",false),"custom_range":int(config.get("range",100))!=100}
static func signal_target(profile: Dictionary,value: float) -> float:
	var signal_value:=clampf(value,0,1)
	return float(profile["limit"])*(2.0*signal_value-1.0 if profile["bipolar"] else signal_value)
