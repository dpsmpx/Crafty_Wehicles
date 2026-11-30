extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Challenge = preload("res://scripts/simulation/challenge.gd")
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func run_test() -> void:
	var model = Blueprint.new()
	model.starter()
	model.add(Vector3i(0,0,-2), "coupler", 2)
	model.add(Vector3i(0,0,-3), "trailer_hitch")
	model.add(Vector3i(0,0,-5), "platform")
	model.add(Vector3i(-2,0,-5), "wheel_free")
	model.add(Vector3i(2,0,-5), "wheel_free")
	model.add(Vector3i(0,1,-5), "cargo")
	check(model.drive_error().is_empty(), "trailer blueprint")
	var plan := Connections.plan(model)
	check(plan.get("groups", []).size() == 2 and plan.get("links", []).size() == 1, "two rigid clusters and articulated edge")
	if not plan.get("error", "").is_empty():
		quit(1)
		return
	var world := Node3D.new()
	root.add_child(world)
	Ground.create(world)
	var assembly := Assembly.new()
	world.add_child(assembly)
	if not assembly.setup(model, Vector3(0,1.6,0)):
		check(false, "assembly setup")
		quit(1)
		return
	check(assembly.bodies.size() == 2 and assembly.joints.size() == 1, "physical joint")
	var carriers := assembly.cargo_bodies()
	check(carriers.size() == 1 and carriers[0] != assembly.driver, "cargo belongs to trailer")
	var trailer: VehicleBody3D = carriers[0]
	check(trailer.mass > 100.0 and assembly.driver.get_meta("cargo_mass") == 0.0, "separate mass")
	for i in range(60):
		await physics_frame
	var start := trailer.global_position
	for i in range(180):
		assembly.apply_input(1.0, 0.0, false)
		await physics_frame
	check(trailer.global_position.distance_to(start) > 0.5, "trailer moves")
	check(assembly.driver.global_position.distance_to(trailer.global_position) < 12, "joint keeps bodies together")
	var mode := Challenge.new()
	world.add_child(mode)
	mode.setup("cargo")
	assembly.driver.position = Vector3(0,1,10)
	trailer.position = Vector3(0,1,-10)
	mode.update_delivery(assembly.driver, carriers)
	check(mode.checkpoint_index == 0, "tractor alone cannot deliver")
	trailer.position = Vector3(0,1,15)
	mode.update_delivery(assembly.driver, carriers)
	check(mode.checkpoint_index == 1, "trailer cargo reaches checkpoint")
	print("Assembly failures: ", failures)
	quit(0 if failures == 0 else 1)
