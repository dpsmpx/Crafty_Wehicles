extends SceneTree
const Config=preload("res://scripts/domain/transmission_config.gd")
const Transmission=preload("res://scripts/simulation/transmission.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Group=preload("res://scripts/domain/group_clipboard.gd")
const Shared=preload("res://scripts/network/shared_build.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var t=Transmission.new()
	check(t.step(0.7,100,0.1,false)==0.7 and t.multiplier==1 and t.displayed_gear==5,"legacy direct")
	check(Config.normalize({"mode":"invalid"}).is_empty() and Config.normalize({"profile":1}).is_empty(),"invalid config")
	t.setup({"mode":"auto","profile":"road"})
	check(t.step(1,0,0.1,false)==1 and is_equal_approx(t.multiplier,1.45),"first gear force")
	check(t.step(1,7,0.1,false)==0 and t.gear==2,"automatic shift and clutch")
	check(t.step(1,7,0.3,false)==1 and is_equal_approx(t.multiplier,1.15),"shift recovery")
	t.step(1,6,0.3,false)
	check(t.gear==2,"shift hysteresis")
	t.step(1,4,0.3,false)
	check(t.gear==1,"automatic downshift")
	t.setup({"mode":"manual","profile":"crawl"})
	check(t.shift(-1) and t.gear==0 and t.step(1,0,0.3,false)==0,"neutral")
	check(t.shift(1) and not t.shift(1),"shift cooldown")
	check(t.step(1,0,0.3,false)==1 and is_equal_approx(t.multiplier,1.8),"crawl force")
	check(t.step(1,5,0.1,false)==0,"speed taper")
	check(t.step(-1,4,0.1,false)==0 and t.direction_blocked,"direction change guard")
	check(t.step(-1,0,0.1,false)==-1 and t.displayed_gear==-1,"reverse")
	var model=Blueprint.new()
	model.starter()
	var before:Dictionary=model.encode()
	var cab:=Vector3i(0,1,0)
	check(model.configure_transmission(cab,{"mode":"manual","profile":"crawl"}),"cab configuration")
	check(not model.configure_transmission(Vector3i.ZERO,{"mode":"auto"}),"noncab rejected")
	var copy=Blueprint.new()
	check(copy.decode(JSON.parse_string(JSON.stringify(model.encode()))) and copy.encode()==model.encode(),"roundtrip")
	var legacy:Dictionary=before.duplicate(true)
	legacy["schema"]=6
	check(copy.decode(legacy) and copy.encode()==before,"legacy migration")
	var group=Group.new()
	check(group.copy_box(model,cab,cab)==1 and group.paste(copy,Vector3i(4,1,0)),"group copy")
	check(copy.parts[Vector3i(4,1,0)]["transmission"]["profile"]=="crawl","copied config")
	var shared=Shared.new()
	shared.setup(model.encode())
	var id:int=model.parts[cab]["id"]
	check(shared.apply(1,JSON.stringify({"type":"transmission","cell":[0,1,0],"part":id,"config":{"mode":"auto","profile":"sport"}}),false),"shared config")
	check(not shared.apply(1,JSON.stringify({"type":"transmission","cell":[0,1,0],"part":id,"config":{"mode":"direct"}}),false),"stale rejected")
	var car:=Assembly.new()
	root.add_child(car)
	if not car.setup(model,Vector3(0,3,0)):
		quit(1)
		return
	car.driver.freeze=true
	car.apply_input(1,0,false,0.1)
	check(is_equal_approx(car.driver.engine_force,1170.0),"physical first gear force")
	check(car.shift_gear(-1),"physical neutral selection")
	car.apply_input(1,0,false,0.3)
	check(is_zero_approx(car.driver.engine_force),"neutral has no traction")
	check(car.shift_gear(1),"physical first gear")
	car.apply_input(1,0,false,0.3)
	check(is_equal_approx(car.driver.engine_force,1170.0),"traction restored")
	check(model.parts[cab]["transmission"]["mode"]=="manual","runtime does not mutate blueprint")
	car.queue_free()
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.cursor=cab
	session.show_transmission_setup()
	await process_frame
	session.queue_free()
	print("Transmission failures: ",failures)
	quit(0 if failures==0 else 1)
