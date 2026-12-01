extends SceneTree
const Ops=preload("res://scripts/domain/signal_ops.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Board=preload("res://scripts/domain/logic_board.gd")
const Templates=preload("res://scripts/domain/templates.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(Catalog.TYPES.size()>=66,"at least 66 parts")
	for a in [0.0,1.0]:
		for b in [0.0,1.0]:
			check(Ops.evaluate("xor",a,b,0,0).x==float(a!=b),"xor truth table")
			check(Ops.evaluate("nand",a,b,0,0).x==float(not(a==1 and b==1)),"nand truth table")
			check(Ops.evaluate("nor",a,b,0,0).x==float(a==0 and b==0),"nor truth table")
	for row in [["add",0.9,0.7,1.0],["subtract",0.3,0.8,0.0],["multiply",0.5,0.4,0.2],["min",0.8,0.4,0.4],["max",0.8,0.4,0.8]]:
		check(is_equal_approx(Ops.evaluate(row[0],row[1],row[2],0,0).x,row[3]),"analog "+row[0])
	check(Ops.evaluate("latch",1,1,0,1)==Vector2.ZERO,"reset priority")
	check(Ops.evaluate("latch",0,0,0,1)==Vector2.ONE,"retained state")
	check(Ops.evaluate("edge",1,0,0,0)==Vector2.ONE and Ops.evaluate("edge",1,0,0,1)==Vector2(0,1),"one tick edge")
	check(is_equal_approx(Ops.evaluate("constant",0,0,0.7,0).x,0.7),"constant")
	var model=Blueprint.new()
	model.starter()
	var battery:=Vector3i(-1,1,-1)
	model.add(battery,"battery_large")
	model.add(Vector3i(-1,1,0),"logic_input")
	model.add(Vector3i(-1,1,1),"logic_latch")
	model.add(Vector3i(0,1,1),"logic_edge")
	model.add(Vector3i(1,1,1),"sensor_charge")
	model.configure_logic(Vector3i(-1,1,0),{"a":1,"out":1})
	model.configure_logic(Vector3i(-1,1,1),{"a":1,"b":2,"out":3})
	model.configure_logic(Vector3i(0,1,1),{"a":3,"out":4})
	model.configure_logic(Vector3i(1,1,1),{"out":5})
	var board:=Board.build(model)
	check(board[1]["sinks"].size()==1,"reset port in logic board")
	var car:=Assembly.new()
	root.add_child(car)
	if not car.setup(model,Vector3(0,3,0)):
		quit(1)
		return
	car.driver.freeze=true
	car.step_energy(0,0.1)
	car.automation.toggle_input(1)
	for i in range(3):
		car.step_energy(0,0.1)
	check(car.automation.read(3)==1 and car.automation.read(4)==1,"actual powered latch and edge")
	car.step_energy(0,0.1)
	check(car.automation.read(4)==0,"edge returns low")
	car.automation.toggle_input(1)
	for i in range(3):
		car.step_energy(0,0.1)
	check(car.automation.read(3)==1,"latch holds")
	check(car.automation.read(5)>0.99,"charge sensor circuit")
	var bid:int=model.parts[battery]["id"]
	car.energy.charge[bid]=0.0
	car.step_energy(0,0.1)
	check(car.automation.read(3)==0 and car.automation.memory.is_empty(),"power loss clears memory")
	car.energy.charge[bid]=100.0
	car.step_energy(0,0.1)
	check(car.automation.read(3)==0 and car.automation.read(4)==0,"no stale signal after power returns")
	car.queue_free()
	var electric=Templates.create("electric_hauler")
	var drive:=Assembly.new()
	root.add_child(drive)
	if electric==null or not drive.setup(electric,Vector3(0,3,0)):
		quit(1)
		return
	drive.driver.freeze=true
	var id:int=electric.parts[battery]["id"]
	drive.apply_input(1,0,false,1.0)
	check(is_equal_approx(drive.driver.engine_force,1500.0),"heavy electric motor powered")
	check(is_equal_approx(float(drive.energy.charge[id]),290.0),"generation and storage balance")
	drive.queue_free()
	print("Advanced signal failures: ",failures)
	quit(0 if failures==0 else 1)
