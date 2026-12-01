extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const WheelConfig=preload("res://scripts/domain/wheel_config.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const PartBatch=preload("res://scripts/ui/part_batch.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")

static func create(blueprint) -> VehicleBody3D:
	var body := VehicleBody3D.new()
	var total_mass := 0.0
	var total_power := 0.0
	var weighted_center := Vector3.ZERO
	var mounts: Array[Dictionary] = []
	var cargo_mass := 0.0
	var cargo_centers: Array[Vector3] = []
	var runtime_parts: Dictionary = {}
	var anchors: Dictionary = {}
	for cell in blueprint.parts:
		var part: Dictionary = blueprint.parts[cell]
		var spec: Dictionary = Catalog.TYPES[part["kind"]]
		var part_mass: float = spec["mass"]
		total_mass += part_mass
		if spec.get("weapon", false):
			mounts.append({"cell": cell, "yaw": int(part["yaw"]), "kind": part["kind"], "id": part["id"]})
		if spec.get("cargo", false):
			cargo_mass += part_mass
		total_power += float(spec.get("power", 0.0))
		var orientation := Orientation.basis(part["yaw"])
		var center := Vector3(cell) + orientation * Catalog.local_center(part["kind"])
		weighted_center += center * part_mass
		if spec.get("cargo", false):
			cargo_centers.append(center)
		var visual: Node3D = Node3D.new() if PartBatch.runtime_batchable(part["kind"]) else Visuals.part(part["kind"],part.get("paint",0))
		var id: int = part["id"]
		var entry := {"id": id, "kind": part["kind"], "cell": cell, "yaw": part["yaw"], "center": center, "mass": part_mass, "visual": visual, "shape": null, "wheel": null, "logic": part.get("logic", {}).duplicate(true),"paint":part.get("paint",0),"weapon_config":part.get("weapon_config",{}).duplicate(true),"wheel_config":part.get("wheel_config",{}).duplicate(true)}
		anchors[cell] = id
		runtime_parts[id] = entry
		if Catalog.is_wheel(part["kind"]):
			var wheel := VehicleWheel3D.new()
			wheel.position = Vector3(cell)
			wheel.use_as_traction = spec.get("drive", false)
			wheel.use_as_steering = spec.get("steer", false)
			var suspension:=Catalog.wheel_profile(part["kind"])
			var tuning: Dictionary=entry["wheel_config"]
			wheel.wheel_radius=suspension["radius"]
			wheel.wheel_rest_length=suspension["rest"]*WheelConfig.factor(tuning,"travel")
			wheel.suspension_travel=suspension["travel"]*WheelConfig.factor(tuning,"travel")
			wheel.suspension_stiffness=suspension["stiffness"]*WheelConfig.factor(tuning,"spring")
			wheel.suspension_max_force=suspension["max_force"]
			wheel.wheel_friction_slip=Catalog.surface_grip(part["kind"],"asphalt",2.5)*WheelConfig.factor(tuning,"grip")
			wheel.damping_compression=suspension["compression"]*WheelConfig.factor(tuning,"damping")
			wheel.damping_relaxation=suspension["relaxation"]*WheelConfig.factor(tuning,"damping")
			wheel.add_child(visual)
			body.add_child(wheel)
			entry["wheel"] = wheel
		else:
			var collision := CollisionShape3D.new()
			var shape := BoxShape3D.new()
			shape.size = Catalog.collision_size(part["kind"])
			collision.shape = shape
			collision.transform = Transform3D(orientation, center)
			body.add_child(collision)
			entry["shape"] = collision
			visual.position = Vector3(cell)
			visual.basis = orientation
			body.add_child(visual)
	body.mass = maxf(total_mass, 1.0)
	body.center_of_mass_mode = RigidBody3D.CENTER_OF_MASS_MODE_CUSTOM
	body.center_of_mass = weighted_center / body.mass
	body.linear_damp = 0.12
	body.angular_damp = 0.35
	body.set_meta("drive_power", total_power)
	body.set_meta("weapon_mounts", mounts)
	body.set_meta("cargo_mass", cargo_mass)
	body.set_meta("cargo_centers", cargo_centers)
	body.set_meta("runtime_parts", runtime_parts)
	var batch:=PartBatch.new()
	batch.name="StaticVisualBatch"
	body.add_child(batch)
	refresh_batch(body)
	var adjacency: Dictionary = {}
	for cell in blueprint.parts:
		var id: int = anchors[cell]
		var neighbors: Array[int] = []
		for other in blueprint.neighbors(cell):
			neighbors.append(anchors[other])
		adjacency[id] = neighbors
	body.set_meta("adjacency", adjacency)
	body.contact_monitor = true
	body.max_contacts_reported = 8
	return body

static func apply_input(body: VehicleBody3D, throttle: float, steer: float, braking: bool,force_multiplier: float=1.0) -> void:
	body.engine_force = clampf(throttle, -1.0, 1.0) * float(body.get_meta("drive_power", 0.0))*force_multiplier if not braking else 0.0
	body.steering = move_toward(body.steering, clampf(steer, -1.0, 1.0) * 0.48, 0.055)
	body.brake = 35.0 if braking else 0.0
	# Body properties preserve legacy API and aggregate telemetry. Per-wheel
	# settings are applied afterwards so the body setters cannot overwrite them.
	for entry in body.get_meta("runtime_parts",{}).values():
		var wheel: VehicleWheel3D=entry.get("wheel")
		if not is_instance_valid(wheel):
			continue
		var tuning: Dictionary=entry.get("wheel_config",{})
		wheel.engine_force=body.engine_force*WheelConfig.factor(tuning,"drive") if wheel.use_as_traction else 0.0
		wheel.steering=body.steering*WheelConfig.factor(tuning,"steering") if wheel.use_as_steering else 0.0
		wheel.brake=body.brake*WheelConfig.factor(tuning,"brake")

# Recompute aggregate properties from surviving runtime modules only.
static func refresh(body: VehicleBody3D, damage) -> void:
	refresh_batch(body)
	var parts: Dictionary = body.get_meta("runtime_parts", {})
	var total_mass := 0.0
	var weighted := Vector3.ZERO
	var power := 0.0
	var cargo := 0.0
	var centers: Array[Vector3] = []
	var mounts: Array[Dictionary] = []
	var cab_alive := not bool(body.get_meta("requires_cab", false))
	for id in parts:
		var entry: Dictionary = parts[id]
		var spec: Dictionary = Catalog.TYPES[entry["kind"]]
		var part_mass: float = entry["mass"]
		total_mass += part_mass
		weighted += Vector3(entry["center"]) * part_mass
		if entry["kind"] == "cab":
			cab_alive = true
		power += float(spec.get("power", 0.0)) * damage.ratio(id)
		if spec.get("cargo", false):
			cargo += part_mass
			centers.append(entry["center"])
		if spec.get("weapon", false):
			mounts.append({"cell": entry["cell"], "yaw": entry["yaw"], "kind": entry["kind"], "id": id})
	body.mass = maxf(total_mass, 1.0)
	body.center_of_mass = weighted / body.mass
	body.set_meta("drive_power", power if cab_alive else 0.0)
	body.set_meta("cargo_mass", cargo)
	body.set_meta("cargo_centers", centers)
	body.set_meta("weapon_mounts", mounts if cab_alive else [])

static func refresh_batch(body: VehicleBody3D) -> void:
	var batch: Node3D=body.get_node_or_null("StaticVisualBatch")
	if not is_instance_valid(batch):
		return
	var records: Dictionary={}
	for id in body.get_meta("runtime_parts",{}):
		var entry: Dictionary=body.get_meta("runtime_parts")[id]
		if PartBatch.runtime_batchable(entry["kind"]):
			records[id]={"kind":entry["kind"],"paint":entry.get("paint",0),"pose":Transform3D(Orientation.basis(entry["yaw"]),Vector3(entry["cell"]))}
	batch.sync(records)
