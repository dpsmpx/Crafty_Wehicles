extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const WheelConfig=preload("res://scripts/domain/wheel_config.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const PartBatch=preload("res://scripts/ui/part_batch.gd")
const WheelBatch=preload("res://scripts/ui/wheel_visual_batch.gd")
const Ground=preload("res://scripts/simulation/test_ground.gd")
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
			collision.shape=Ground.box_shape(Catalog.collision_size(part["kind"]))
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
	rebuild_runtime_index(body)
	var batch:=PartBatch.new()
	batch.name="StaticVisualBatch"
	body.add_child(batch)
	refresh_batch(body)
	var wheel_batch:=WheelBatch.new()
	wheel_batch.name="WheelVisualBatch"
	body.add_child(wheel_batch)
	wheel_batch.rebuild(runtime_parts)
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

# Rebuild only on spawn or topology change. Entries are references to the
# runtime part dictionaries; order remains stable for energy allocation.
static func rebuild_runtime_index(body: VehicleBody3D) -> void:
	var parts: Dictionary=body.get_meta("runtime_parts",{})
	var ids: Array=parts.keys()
	ids.sort()
	var index: Dictionary={"wheels":[],"motors":[],"lamps":[],"logic":[],"switches":[],"cab":{}}
	for id in ids:
		var entry: Dictionary=parts[id]
		var spec: Dictionary=Catalog.TYPES[entry["kind"]]
		if is_instance_valid(entry["wheel"]):
			var tuning: Dictionary=entry["wheel_config"]
			var grip: Dictionary={}
			for surface in ["asphalt","grass","gravel","mud","ice"]:
				var base: float={"asphalt":2.5,"grass":1.85,"gravel":1.55,"mud":0.95,"ice":0.45}[surface]
				grip[surface]=Catalog.surface_grip(entry["kind"],surface,base)*WheelConfig.factor(tuning,"grip")
			index["wheels"].append({"wheel":entry["wheel"],"drive":WheelConfig.factor(tuning,"drive"),"steer":WheelConfig.factor(tuning,"steering"),"brake":WheelConfig.factor(tuning,"brake"),"grip":grip})
		if spec.has("power"):
			index["motors"].append(entry)
		if entry["kind"]=="lamp":
			index["lamps"].append(entry)
		if not entry.get("logic",{}).is_empty():
			index["logic"].append(entry)
		if entry["kind"]=="switch":
			index["switches"].append(entry)
		if entry["kind"]=="cab":
			index["cab"]=entry
	body.set_meta("runtime_index",index)

static func apply_input(body: VehicleBody3D, throttle: float, steer: float, braking: bool,force_multiplier: float=1.0) -> void:
	var force:=clampf(throttle,-1.0,1.0)*float(body.get_meta("drive_power",0.0))*force_multiplier if not braking else 0.0
	var steering:=move_toward(body.steering,clampf(steer,-1.0,1.0)*0.48,0.055)
	var brake_force:=35.0 if braking else 0.0
	# VehicleBody setters propagate to wheels. Avoid redundant writes and
	# reapply individual factors only where the actual value differs.
	if body.engine_force!=force:
		body.engine_force=force
	if body.steering!=steering:
		body.steering=steering
	if body.brake!=brake_force:
		body.brake=brake_force
	for entry in body.get_meta("runtime_index",{}).get("wheels",[]):
		var wheel: VehicleWheel3D=entry["wheel"]
		if not is_instance_valid(wheel):
			continue
		var wheel_force: float=force*entry["drive"] if wheel.use_as_traction else 0.0
		var wheel_steer: float=steering*entry["steer"] if wheel.use_as_steering else 0.0
		var wheel_brake: float=brake_force*entry["brake"]
		if not is_equal_approx(wheel.engine_force,wheel_force):
			wheel.engine_force=wheel_force
		if not is_equal_approx(wheel.steering,wheel_steer):
			wheel.steering=wheel_steer
		if not is_equal_approx(wheel.brake,wheel_brake):
			wheel.brake=wheel_brake

# Recompute aggregate properties from surviving runtime modules only.
static func refresh(body: VehicleBody3D, damage, topology_changed: bool = true) -> void:
	if topology_changed:
		rebuild_runtime_index(body)
		refresh_batch(body)
		var wheel_batch:=body.get_node_or_null("WheelVisualBatch")
		if is_instance_valid(wheel_batch):
			wheel_batch.rebuild(body.get_meta("runtime_parts",{}))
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
