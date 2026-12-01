extends SceneTree
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Ground=preload("res://scripts/simulation/test_ground.gd")
const Trace=preload("res://scripts/ui/performance_trace.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var model=Blueprint.new()
	model.starter()
	var a:=Factory.create(model)
	var b:=Factory.create(model)
	for i in range(4):
		Factory.apply_input(a,0,1,false,1.0,1.0/60.0)
	for i in range(8):
		Factory.apply_input(b,0,1,false,1.0,1.0/120.0)
	check(is_equal_approx(a.steering,b.steering),"equal steering after equal elapsed time")
	a.free()
	b.free()
	Engine.physics_ticks_per_second=120
	var world:=Node3D.new()
	root.add_child(world)
	Ground.solid(world,Vector3(0,-0.5,0),Vector3(200,1,200),Color.WHITE)
	var car:=Assembly.new()
	world.add_child(car)
	check(car.setup(model,Vector3(0,2,0)),"120 Hz physical assembly")
	if not is_instance_valid(car.driver):
		quit(1)
		return
	var dt:=1.0/120.0
	for i in range(120):
		await physics_frame
		car.step_damage(dt)
		car.apply_input(0,0,false,dt)
	var start:=car.driver.global_position
	for i in range(360):
		await physics_frame
		car.step_damage(dt)
		car.apply_input(1,0,false,dt)
	check(car.driver.global_position.distance_to(start)>0.5,"120 Hz real motion")
	check(is_finite(car.driver.linear_velocity.length()) and is_finite(car.driver.global_position.length()),"120 Hz finite state")
	check(car.driver.get_meta("runtime_index")["wheels"].size()==4,"all wheels retained")
	var trace=Trace.new()
	for i in range(240):
		trace.physics_tick(100)
		trace.observe(dt)
	var stats:=trace.snapshot()
	check(is_equal_approx(stats["observed_physics_hz"],120.0),"observed physics rate")
	check(is_equal_approx(stats["script_cpu_ms_per_second"],12.0),"script CPU per second")
	world.queue_free()
	print("Physics rate failures: ",failures)
	quit(0 if failures==0 else 1)
