extends SceneTree
const Trace=preload("res://scripts/ui/performance_trace.gd")
const Ground=preload("res://scripts/simulation/test_ground.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
const Batch=preload("res://scripts/ui/static_geometry_batch.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var trace=Trace.new()
	for i in range(240):
		trace.observe(1.0/120.0)
		if i%2==0:
			trace.physics_tick(100)
	var data:Dictionary=trace.snapshot()
	check(is_equal_approx(data["fps"],120.0) and data["p95_ms_upper"]==9 and data["missed_120"]==0 and data["physics_ticks"]==120,"120 FPS window")
	check(data["script_tick_mean_us"]==100.0,"physics script metrics")
	trace.observe(0.05)
	check(trace.snapshot()["missed_120"]==1,"slow frame")
	trace.observe(1.0)
	check(trace.frames==0 and trace.physics_ticks==0,"pause clears window")
	trace.event("copy_regression",{"marker":"FULL_LOG_TEST"})
	check(Trace.read_full_log().contains("FULL_LOG_TEST"),"engine log flushed and readable")
	var wheel:=Visuals.part("wheel_offroad_drive")
	check(wheel.get_child_count()==11,"full eight-tread wheel geometry")
	var reduction:=Batch.batch_wheel(wheel)
	check(reduction==7 and wheel.get_child_count()==4,"exact wheel instancing")
	var count:=0
	for child in wheel.get_children():
		if child is MultiMeshInstance3D:
			count=child.multimesh.instance_count
	check(count==8,"all eight tread instances retained")
	wheel.free()
	var world:=Node3D.new()
	root.add_child(world)
	Ground.create(world)
	var bodies:=0
	var meshes:=0
	for node in world.get_children():
		if node is StaticBody3D:
			bodies+=1
		elif node is MultiMeshInstance3D:
			meshes+=node.multimesh.instance_count
	check(bodies==12 and meshes>=15,"terrain keeps collision bodies and repeated visuals")
	check(Ground.box_shape(Vector3.ONE)==Ground.box_shape(Vector3.ONE),"immutable shape reused")
	world.queue_free()
	print("Performance trace failures: ",failures)
	quit(0 if failures==0 else 1)
