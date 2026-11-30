extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Connections = preload("res://scripts/domain/connections.gd")
var failures := 0

func check(ok: bool, description: String) -> void:
	if not ok:
		push_error(description)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func design(kind: String):
	var model = Blueprint.new()
	model.starter()
	var up := Orientation.turn(0, Vector3.RIGHT, -1)
	var down := Orientation.turn(0, Vector3.RIGHT, 1)
	model.add(Vector3i(0,1,1), kind, up)
	model.add(Vector3i(0,2,1), "actuator_head", down)
	model.add(Vector3i(0,3,1), "block")
	model.add(Vector3i(-1,1,1), "battery")
	return model

func run_test() -> void:
	for kind in ["piston", "servo"]:
		var model = design(kind)
		var original: Dictionary = model.encode()
		var plan := Connections.plan(model)
		check(model.drive_error().is_empty(), "valid powered mechanism")
		check(plan.get("groups", []).size() == 2, "two bodies")
		var assembly := Assembly.new()
		root.add_child(assembly)
		if not assembly.setup(model, Vector3(0,5,0)):
			quit(1)
			return
		assembly.driver.freeze = true
		var link: Dictionary = assembly.actuators()[0]
		check(link["joint"] is SliderJoint3D if kind == "piston" else link["joint"] is HingeJoint3D, "physical joint type")
		var moving: VehicleBody3D = link["b"]
		moving.gravity_scale = 0.0
		for i in range(3):
			await physics_frame
		assembly.adjust_actuator(1)
		assembly.adjust_actuator(1)
		var charge: float = assembly.energy.storage_ratio()
		for i in range(90):
			assembly.step_energy(0.0, 1.0/60.0)
			await physics_frame
		check(absf(float(link["position"])) > 0.07, "mechanism moves: " + kind)
		check(assembly.energy.storage_ratio() < charge, "mechanism consumes energy")
		check(model.encode() == original, "immutable blueprint")
		check(not assembly.toggle_hitch(), "actuator not manual hitch")
		assembly.hit_part(assembly.driver, link["part_a"], 10000.0)
		check(link["broken"] and assembly.joints.is_empty(), "destroyed actuator releases joint")
		assembly.queue_free()
		await process_frame
	print("Actuator failures: ", failures)
	quit(0 if failures == 0 else 1)
