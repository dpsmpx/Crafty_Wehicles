extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const LogicBoard = preload("res://scripts/domain/logic_board.gd")
const Logistics = preload("res://scripts/simulation/logistics.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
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
	model.add(Vector3i(0,1,1), "sensor_distance")
	model.add(Vector3i(-1,1,1), "battery")
	model.add(Vector3i(-1,1,0), "logic_compare")
	model.add(Vector3i(-1,1,-1), "logic_input")
	model.add(Vector3i(1,1,1), "switch")
	model.add(Vector3i(1,1,0), "switch")
	model.configure_logic(Vector3i(0,1,1), {"out":1})
	model.configure_logic(Vector3i(-1,1,0), {"a":1,"out":2,"threshold":0.5})
	model.configure_logic(Vector3i(-1,1,-1), {"a":3,"out":3})
	model.configure_logic(Vector3i(0,1,0), {"a":3,"b":2})
	model.configure_logic(Vector3i(1,1,1), {"a":3})
	var board := LogicBoard.build(model)
	check(board.size() == 16 and board[0]["sources"].size() == 1 and board[0]["sinks"].size() == 1, "channel board wiring")
	check(board[2]["sinks"].size() == 2, "one source multiple consumers")
	var assembly := Assembly.new()
	root.add_child(assembly)
	if not assembly.setup(model,Vector3(0,4,0)):
		quit(1)
		return
	assembly.driver.freeze = true
	var s1: int = model.parts[Vector3i(1,1,1)]["id"]
	var s2: int = model.parts[Vector3i(1,1,0)]["id"]
	assembly.energy.set_switch(s2,false)
	assembly.automation.toggle_input(3)
	assembly.automation.drive_enabled = true
	for i in range(3):
		assembly.apply_input(0,0,false)
		await physics_frame
	check(assembly.driver.engine_force > 0, "opt-in auto throttle")
	check(assembly.energy.switch_closed(s1) and not assembly.energy.switch_closed(s2), "independent manual and logic switches")
	assembly.apply_input(-0.5,0,false)
	check(assembly.driver.engine_force < 0, "manual reverse overrides auto throttle")
	var obstacles := Node3D.new()
	root.add_child(obstacles)
	Ground.solid(obstacles,Vector3(0,5,4),Vector3(2,2,1),Color.WHITE)
	for i in range(12):
		assembly.apply_input(1,0,false)
		await physics_frame
	check(assembly.automation.read(2) == 1.0 and assembly.driver.engine_force == 0 and assembly.driver.brake > 0, "actual sensor commands brake")
	assembly.automation.enabled = false
	assembly.apply_input(1,0,false)
	check(assembly.driver.engine_force > 0, "disable automation restores manual driving")
	assembly.queue_free()
	await process_frame
	var freight = Blueprint.new()
	freight.starter()
	freight.add(Vector3i(0,1,1),"gripper")
	freight.add(Vector3i(-1,1,1),"battery")
	freight.add(Vector3i(-1,1,0),"logic_input")
	freight.configure_logic(Vector3i(-1,1,0),{"a":1,"out":1})
	freight.configure_logic(Vector3i(0,1,1),{"a":1})
	var carrier := Assembly.new()
	root.add_child(carrier)
	if not carrier.setup(freight,Vector3(10,4,0)):
		quit(1)
		return
	carrier.driver.freeze = true
	var mission := Logistics.new()
	root.add_child(mission)
	mission.setup(carrier)
	mission.crate.gravity_scale = 0.0
	mission.crate.global_position = Vector3(10,5,2.8)
	for i in range(3):
		await physics_frame
	carrier.automation.toggle_input(1)
	carrier.step_energy(0,1.0/60.0)
	check(not mission.active.is_empty() and is_instance_valid(mission.joint), "automatic pickup")
	carrier.automation.toggle_input(1)
	carrier.step_energy(0,1.0/60.0)
	check(mission.active.is_empty(), "automatic release")
	print("Extended automation failures: ", failures)
	quit(0 if failures == 0 else 1)
