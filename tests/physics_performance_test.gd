extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Ground=preload("res://scripts/simulation/test_ground.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var requested:=int(OS.get_environment("CV_BENCH_PHYSICS_HZ"))
	if requested in [60,120]:
		Engine.physics_ticks_per_second=requested
	var hz:=Engine.physics_ticks_per_second
	var dt:=1.0/float(hz)
	var world:=Node3D.new()
	root.add_child(world)
	Ground.solid(world,Vector3(0,-0.5,0),Vector3(200,1,200),Color.WHITE)
	var model=Blueprint.new()
	model.starter()
	# Dense upper chassis: many structural parts, four wheels and one motor.
	for y in range(2,7):
		for x in range(-1,2):
			for z in range(-1,2):
				model.add(Vector3i(x,y,z),"block")
	var car:=Assembly.new()
	world.add_child(car)
	if not car.setup(model,Vector3(0,2,0)):
		check(false,"setup")
		quit(1)
		return
	var body:=car.driver
	var index: Dictionary=body.get_meta("runtime_index")
	check(index["wheels"].size()==4 and index["motors"].size()==1 and index["logic"].is_empty(),"only active components indexed")
	check(not index["cab"].is_empty() and not car.combat_disabled(),"cab index")
	var script_total:=0
	var script_peak:=0
	var start:=Time.get_ticks_usec()
	for i in range(4*hz):
		await physics_frame
		var tick:=Time.get_ticks_usec()
		car.step_damage(dt)
		car.apply_input(0.25 if i<3*hz else 0.0,0.0,i>=3*hz,dt)
		var cost:=Time.get_ticks_usec()-tick
		script_total+=cost
		script_peak=maxi(script_peak,cost)
	check(is_finite(body.linear_velocity.length()) and is_finite(body.global_position.length()),"finite simulated motion")
	var wall:=Time.get_ticks_usec()-start
	print("Physics benchmark: engine=",ProjectSettings.get_setting("physics/3d/physics_engine","default")," parts=",model.parts.size()," hz=",hz," ticks=",4*hz," script_mean_us=",float(script_total)/(4*hz)," script_cpu_ms_per_sim_second=",float(script_total)/4000.0," script_peak_us=",script_peak," wall_us=",wall)
	var motor_id: int=model.parts[Vector3i(0,1,-1)]["id"]
	car.hit_part(body,motor_id,10.0)
	check(body.get_meta("runtime_index")==index,"partial damage retains topology cache")
	car.hit_part(body,motor_id,100000.0)
	check(body.get_meta("runtime_index")["motors"].is_empty(),"destroyed motor removed from cache")
	car.step_energy(1.0,dt)
	check(float(body.get_meta("drive_power"))==0.0,"no stale motor power")
	var wheel_id: int=model.parts[Vector3i(-2,0,-1)]["id"]
	car.hit_part(body,wheel_id,100000.0)
	check(body.get_meta("runtime_index")["wheels"].size()==3,"destroyed wheel removed from cache")
	car.apply_input(0,0,true)
	print("Physics performance failures: ",failures)
	quit(0 if failures==0 else 1)
