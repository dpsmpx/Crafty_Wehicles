extends RefCounted

# Integer percentages keep imported values bounded and deterministic.
# All 100 means the original catalog profile. Signed steering allows rear
# counter-steering; zero drive/brake intentionally disconnects that wheel.
const FIELDS: Dictionary={
	"spring":[60,150,100],
	"travel":[75,125,100],
	"damping":[70,150,100],
	"grip":[80,120,100],
	"steering":[-100,150,100],
	"drive":[0,100,100],
	"brake":[0,150,100]
}
static func defaults() -> Dictionary:
	var result: Dictionary={}
	for key in FIELDS:
		result[key]=FIELDS[key][2]
	return result

static func normalize(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	var result:=defaults()
	for key in value:
		if not FIELDS.has(key):
			return {}
		var v: Variant=value[key]
		var limits: Array=FIELDS[key]
		if not (v is int or v is float) or not is_finite(float(v)) or float(v)!=floorf(float(v)) or v<limits[0] or v>limits[1]:
			return {}
		result[key]=int(v)
	return result

static func factor(config: Dictionary,key: String) -> float:
	return float(config.get(key,100))/100.0
