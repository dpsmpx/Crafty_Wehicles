extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Clipboard = preload("res://scripts/domain/group_clipboard.gd")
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
	model.add(Vector3i(0,1,1), "piston", Orientation.turn(0,Vector3.RIGHT,-1))
	model.add(Vector3i(0,2,1), "actuator_head", Orientation.turn(0,Vector3.RIGHT,1))
	model.add(Vector3i(-1,1,1), "battery")
	model.add(Vector3i(-1,1,0), "logic_input")
	model.add(Vector3i(-1,1,-1), "logic_timer")
	model.add(Vector3i(-2,1,1), "logic_not")
	model.add(Vector3i(-2,1,0), "logic_and")
	model.configure_logic(Vector3i(-1,1,0), {"a":1,"out":1})
	model.configure_logic(Vector3i(-1,1,-1), {"a":1,"out":2,"threshold":0.1})
	model.configure_logic(Vector3i(-2,1,1), {"a":1,"out":3})
	model.configure_logic(Vector3i(-2,1,0), {"a":1,"b":2,"out":4})
	model.configure_logic(Vector3i(0,1,1), {"a":4})
	var original: Dictionary = model.encode()
	var copy = Blueprint.new()
	check(copy.decode(JSON.parse_string(JSON.stringify(original))) and copy.encode() == original, "logic save roundtrip")
	check(not copy.configure_logic(Vector3i(-1,1,0), {"a":17}), "invalid channel rejected")
	var bad: Dictionary = original.duplicate(true)
	for row in bad["parts"]:
		if row.has("logic"):
			row["logic"]["out"] = 99
			break
	check(not copy.decode(bad) and copy.encode() == original, "invalid import atomic")
	var clipboard = Clipboard.new()
	clipboard.copy_box(copy, Vector3i(-1,1,0), Vector3i(-1,1,0))
	check(clipboard.paste(copy, Vector3i(8,1,0)) and copy.parts[Vector3i(8,1,0)]["logic"]["out"] == 1, "group config preserved")
	var assembly := Assembly.new()
	root.add_child(assembly)
	if not assembly.setup(model,Vector3(0,5,0)):
		quit(1)
		return
	assembly.driver.freeze = true
	var link: Dictionary = assembly.actuators()[0]
	link["b"].gravity_scale = 0.0
	assembly.automation.toggle_input(1)
	for i in range(110):
		assembly.step_energy(0,1.0/60.0)
		await physics_frame
	check(assembly.automation.read(1) == 1.0 and assembly.automation.read(2) == 1.0 and assembly.automation.read(3) == 0.0 and assembly.automation.read(4) == 1.0, "synchronous logic chain")
	check(float(link["target"]) == 1.0 and absf(float(link["position"])) > 0.05, "automated physical actuator moves")
	assembly.automation.toggle_input(1)
	for i in range(4):
		assembly.step_energy(0,1.0/60.0)
	check(assembly.automation.read(3) == 1.0 and float(link["target"]) == 0.0, "signal reset")
	assembly.hit_part(assembly.driver, model.parts[Vector3i(-1,1,1)]["id"], 10000.0)
	assembly.step_energy(0,1.0/60.0)
	check(assembly.automation.read(3) == 0.0, "unpowered logic off")
	check(model.encode() == original, "runtime immutable")
	print("Logic failures: ", failures)
	quit(0 if failures == 0 else 1)
