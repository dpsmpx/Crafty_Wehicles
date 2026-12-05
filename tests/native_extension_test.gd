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
	var viewport:=SubViewport.new()
	root.add_child(viewport)
	var gate=preload("res://scripts/ui/native_render_gate.gd").new()
	check(not gate.activate(viewport,false,1,100) and not viewport.disable_3d,"invalid first texture keeps stock 3D")
	check(not gate.activate(viewport,true,0,100) and not viewport.disable_3d,"unpublished frame keeps stock 3D")
	check(gate.activate(viewport,true,1,100) and viewport.disable_3d,"valid first frame disables stock 3D")
	check(gate.observe(1,1000) and gate.observe(2,1800) and not gate.observe(2,3800),"watchdog detects stalled presentation")
	gate.release()
	check(not viewport.disable_3d and not gate.active(),"fallback restores stock 3D")
	viewport.disable_3d=true
	check(not gate.activate(viewport,true,5,100) and viewport.disable_3d,"does not steal disabled viewport")
	gate.release()
	check(viewport.disable_3d,"unowned viewport untouched")
	viewport.queue_free()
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
	var collector=preload("res://scripts/ui/native_scene_packet.gd").new()
	var mat:=StandardMaterial3D.new()
	mat.roughness=0.37
	mat.metallic=0.65
	mat.metallic_specular=0.23
	collector.collect_mesh(BoxMesh.new(),mat,Transform3D.IDENTITY,1)
	check(collector.last_error.is_empty() and not collector.materials.is_empty() and collector.materials.size()==int(collector.vertices.size()/12)*3,"material attributes follow every vertex")
	check(is_equal_approx(collector.materials[0],0.37) and is_equal_approx(collector.materials[1],0.65) and is_equal_approx(collector.materials[2],0.23),"material parameters preserved")
	var rejected=preload("res://scripts/ui/native_scene_packet.gd").new()
	mat.emission_enabled=true
	rejected.collect_mesh(BoxMesh.new(),mat,Transform3D.IDENTITY,1)
	check(not rejected.last_error.is_empty() and rejected.vertices.is_empty(),"unsupported emission rejected rather than silently dropped")
	if OS.get_name()!="Android":
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO) and bridge.preview_state()==0 and bridge.take_preview().is_empty(),"unsupported desktop preview falls back safely")
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO,true),"unsupported desktop batch falls back safely")
		check(not bridge.request_preview(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO,false,true),"unsupported shared texture falls back safely")
		check(not bridge.start_stream(Vector2i(640,360),Vector3(0,5,-9),Vector3.ZERO),"unsupported stream falls back safely")
		check(not session.get_viewport().disable_3d,"unsupported stream preserves stock viewport")
	session.held["gas"]=true
	for i in range(240):
		await physics_frame
	session.held.clear()
	check(bridge.last_sequence>300 and bridge.latest_payload()!=first,"native snapshot follows driven vehicle")
	var report=preload("res://scripts/ui/device_report.gd").new()
	report.start({"backend":"native_gles3_experimental"},PackedInt64Array([10,8,2,5,1]))
	var metrics:Dictionary={"physics_ms":1.0,"process_ms":2.0,"draw_calls":3,"objects":4,"memory_bytes":100,"native_stats":PackedInt64Array([40,38,5,25,3])}
	for i in range(81):
		report.observe(0.25,metrics)
	check(report.complete and report.text().contains("Native selected frames: 20") and report.text().contains("backend: native_gles3_experimental"),"native report counts acquired frames rather than serial gaps")
	var abba=preload("res://scripts/ui/native_abba.gd").new()
	abba.start({"test":"synthetic"})
	var tick_count:=0
	for phase in range(4):
		var expected:String=abba.expected()
		check(expected==["godot","native_gles3_experimental","native_gles3_experimental","godot"][phase],"ABBA backend order")
		var counters:=PackedInt64Array([0,0,0,0,0]) if phase in [1,2] else PackedInt64Array()
		check(abba.observe(0.25,expected,counters,tick_count)=="","ABBA begins warmup")
		for i in range(16):
			tick_count+=30
			abba.observe(0.25,expected,counters,tick_count)
		check(abba.stage=="measure","ABBA excludes warmup")
		var event:=""
		for i in range(80):
			tick_count+=30
			if phase in [1,2]:
				counters[0]+=3
				counters[1]+=3
				counters[3]+=2
			event=abba.observe(0.25,expected,counters,tick_count)
		check(event==("done" if phase==3 else "next"),"ABBA pass completes")
	check(abba.complete and abba.results.size()==4 and is_equal_approx(float(abba.summary()["stock_fps"]),4.0) and is_equal_approx(float(abba.summary()["native_selected_fps"]),8.0),"ABBA uses distinct native acquisitions")
	abba.start({})
	abba.observe(0.25,"godot",PackedInt64Array(),0)
	check(abba.observe(0.25,"native_gles3_experimental",PackedInt64Array(),0)=="abort" and not abba.complete,"ABBA cancels mixed backend")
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
