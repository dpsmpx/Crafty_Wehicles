extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
const Challenge = preload("res://scripts/simulation/challenge.gd")
var failures := 0

func check(condition: bool, description: String) -> void:
	if not condition:
		push_error(description)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func run_test() -> void:
	var model = Blueprint.new()
	model.starter()
	var original := Factory.create(model)
	var mass := original.mass
	original.free()
	check(model.add(Vector3i(0, 2, 0), "cargo"), "cargo part")
	check(model.add(Vector3i(0, 1, 1), "pulse"), "weapon part")
	check(model.add(Vector3i(1, 1, 0), "armor"), "armor part")
	check(model.add(Vector3i(0, 0, -2), "coupler"), "coupler part")
	check(model.drive_error().is_empty(), "extended blueprint connected")
	var body := Factory.create(model)
	check(body.mass == mass + 209.0, "extended modules affect vehicle mass")
	check(body.get_meta("cargo_mass") == 100.0, "cargo mass tracked")
	check(body.get_meta("weapon_mounts").size() == 1, "mount tracked")
	root.add_child(body)
	body.freeze = true
	var mode := Challenge.new()
	root.add_child(mode)
	mode.setup("cargo")
	for point in mode.checkpoints:
		body.position = point + Vector3.UP
		mode.update_delivery(body)
	check(mode.finished and mode.checkpoint_index == 4, "ordered delivery checkpoints")
	var battle := Challenge.new()
	root.add_child(battle)
	battle.setup("battle")
	check(battle.targets.size() == 3, "three target bodies")
	check(not battle.finished, "initial battle active")
	print("Challenge failures: ", failures)
	quit(0 if failures == 0 else 1)
