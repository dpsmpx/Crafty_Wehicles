extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
var failures := 0

func check(condition: bool, description: String) -> void:
	if not condition:
		push_error(description)
		failures += 1

func _initialize() -> void:
	var model = Blueprint.new()
	model.starter()
	check(model.parts.size() == 15, "starter part count")
	check(model.drive_error().is_empty(), "starter driveable")
	check(not model.add(Vector3i.ZERO, "block"), "reject overlaps")
	check(not model.add(Vector3i(17, 0, 0), "block"), "reject bounds")
	check(not model.add(Vector3i(0, 4, 0), "unknown"), "reject unknown part")
	check(model.add(Vector3i(8, 0, 8), "block"), "allow disconnected edit")
	check(not model.drive_error().is_empty(), "reject disconnected vehicle")
	model.remove(Vector3i(8, 0, 8))
	var saved: Variant = JSON.parse_string(JSON.stringify(model.encode()))
	var copy = Blueprint.new()
	check(copy.decode(saved), "JSON round trip")
	check(copy.parts.size() == model.parts.size(), "round trip count")
	saved["parts"].append(saved["parts"][0])
	check(not copy.decode(saved), "reject duplicate cell and id")
	check(copy.parts.size() == 15, "transactional decode")
	var body := Factory.create(copy)
	check(body.mass > 0 and body.get_child_count() > 0, "assembled vehicle")
	Factory.apply_input(body, 1.0, 0.2, false)
	check(body.engine_force > 0, "drive input")
	Factory.apply_input(body, 1.0, 0.0, true)
	check(body.engine_force == 0 and body.brake > 0, "brake overrides gas")
	body.free()
	print("Domain test failures: ", failures)
	quit(0 if failures == 0 else 1)
