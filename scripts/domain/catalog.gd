extends RefCounted

# Stable IDs; new types are added, not inferred from their appearance.
const TYPES = {
	"block": {"mass": 22.0, "color": Color(0.23, 0.53, 0.65), "name": "Block"},
	"cab": {"mass": 35.0, "color": Color(0.95, 0.68, 0.22), "name": "Cab"},
	"motor": {"mass": 45.0, "color": Color(0.67, 0.32, 0.19), "power": 650.0, "name": "Motor"},
	"wheel_drive": {"mass": 9.0, "color": Color(0.12, 0.15, 0.18), "wheel": true, "drive": true, "name": "Drive wheel"},
	"wheel_steer": {"mass": 9.0, "color": Color(0.16, 0.19, 0.22), "wheel": true, "steer": true, "name": "Steer wheel"},
	"wheel_free": {"mass": 9.0, "color": Color(0.2, 0.22, 0.25), "wheel": true, "name": "Free wheel"}
}

static func is_wheel(kind: String) -> bool:
	return TYPES.has(kind) and TYPES[kind].get("wheel", false)
