extends RefCounted
const MODES:=["direct","auto","manual"]
const PROFILES:=["road","crawl","sport"]
const DEFAULT: Dictionary={"mode":"direct","profile":"road"}
# Arcade force multipliers and speed bands (m/s), not real gear ratios.
const BANDS: Dictionary={
	"road":{"force":[1.45,1.15,0.90,0.68],"speed":[8.0,15.0,24.0,35.0]},
	"crawl":{"force":[1.80,1.40,1.05,0.80],"speed":[5.0,10.0,16.0,24.0]},
	"sport":{"force":[1.25,1.05,0.85,0.72],"speed":[11.0,20.0,31.0,45.0]}
}
static func normalize(value: Variant) -> Dictionary:
	if not value is Dictionary:
		return {}
	for key in value:
		if key not in ["mode","profile"]:
			return {}
	var mode: Variant=value.get("mode","direct")
	var profile: Variant=value.get("profile","road")
	if not mode is String or mode not in MODES or not profile is String or profile not in PROFILES:
		return {}
	return DEFAULT.duplicate() if mode=="direct" else {"mode":mode,"profile":profile}
