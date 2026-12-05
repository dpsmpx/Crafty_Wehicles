extends SceneTree
var failures:=0
func check(ok:bool,description:String)->void:
	if not ok:
		push_error(description)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(ClassDB.class_exists("CVNativePoseBridge"),"native extension registered")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.start_test()
	for i in range(120):
		await physics_frame
	var bridge=session.native_pose_bridge
	check(bridge.state=="streaming" and bridge.last_sequence>100,"real game physics produces native packets")
	var first:PackedByteArray=bridge.latest_payload()
	check(first.size()==384,"native snapshot has six matrices")
	check(bridge.geometry_vertices>0 and bridge.geometry_triangles>0,"native geometry captured from actual batched scene")
	if OS.get_name()!="Android":
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO) and bridge.preview_state()==0 and bridge.take_preview().is_empty(),"unsupported desktop preview falls back safely")
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO,true),"unsupported desktop batch falls back safely")
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO,false,true),"unsupported shared texture falls back safely")
		check(not bridge.start_stream(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO),"unsupported stream falls back safely")
	session.held["gas"]=true
	for i in range(240):
		await physics_frame
	session.held.clear()
	check(bridge.last_sequence>300 and bridge.latest_payload()!=first,"native snapshot follows driven vehicle")
	var generation:int=bridge.generation
	session.spawn_vehicle()
	for i in range(20):
		await physics_frame
	check(bridge.state=="streaming" and bridge.generation>generation and bridge.last_sequence<20,"respawn clears and renews native stream")
	session.show_editor()
	await process_frame
	check(bridge.state=="idle" and bridge.latest_payload().is_empty() and bridge.geometry_vertices==0,"editor releases native stream and geometry")
	session.queue_free()
	print("Native extension gameplay failures: ",failures)
	quit(0 if failures==0 else 1)
