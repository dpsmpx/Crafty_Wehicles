extends RefCounted
const WheelConfig=preload("res://scripts/domain/wheel_config.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")

const PROFILES := {
	"asphalt":{"grip":2.5,"drag":0.0,"name":"Asphalt"},
	"grass":{"grip":1.85,"drag":0.10,"name":"Grass"},
	"gravel":{"grip":1.55,"drag":0.18,"name":"Gravel"},
	"mud":{"grip":0.95,"drag":0.65,"name":"Mud"},
	"ice":{"grip":0.45,"drag":0.035,"name":"Ice"}
}
static func profile(id: String) -> Dictionary:
	return PROFILES.get(id,PROFILES["asphalt"])

static func update(body: VehicleBody3D) -> void:
	var parts: Dictionary = body.get_meta("runtime_parts",{})
	var count := 0
	var contacted := 0
	var drag := 0.0
	var lowest := INF
	var dominant := ""
	for entry in parts.values():
		var wheel: VehicleWheel3D = entry.get("wheel")
		if not is_instance_valid(wheel):
			continue
		count += 1
		if not wheel.is_in_contact():
			continue
		var collider := wheel.get_contact_body()
		var id: String = collider.get_meta("surface","asphalt") if is_instance_valid(collider) else "asphalt"
		if not PROFILES.has(id):
			id = "asphalt"
		var spec := profile(id)
		var grip:=Catalog.surface_grip(entry["kind"],id,float(spec["grip"]))*WheelConfig.factor(entry.get("wheel_config",{}),"grip")
		wheel.wheel_friction_slip=grip
		drag += float(spec["drag"])
		contacted += 1
		if grip<lowest:
			lowest=grip
			dominant = id
	body.set_meta("surface",dominant)
	body.set_meta("surface_contacts",contacted)
	if contacted > 0 and count > 0 and drag > 0:
		var velocity := body.linear_velocity
		velocity.y = 0.0
		body.apply_central_force(-velocity * body.mass * drag / float(count))
