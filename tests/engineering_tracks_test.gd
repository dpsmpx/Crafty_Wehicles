extends SceneTree
const Tracks=preload("res://scripts/domain/tracks.gd")
const TrackWorld=preload("res://scripts/simulation/track_world.gd")
const Run=preload("res://scripts/simulation/track_run.gd")
const Career=preload("res://scripts/domain/career.gd")
const Results=preload("res://scripts/persistence/results.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Surface=preload("res://scripts/simulation/surface.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(Tracks.TRACKS.size()==9,"nine maps")
	for id in ["ice_slalom","ridge_bridge","precision_yard","freight_terminal","hill_proving_ground"]:
		check(Career.track_requirement(id)<999 and Career.track_requirement(id)>0,"career progression "+id)
	var map:=Node3D.new()
	root.add_child(map)
	TrackWorld.create(map,"ridge_bridge")
	var vehicle:=VehicleBody3D.new()
	map.add_child(vehicle)
	vehicle.freeze=true
	var run:=Run.new()
	map.add_child(run)
	run.setup("ridge_bridge")
	vehicle.position=Vector3(0,1,10)
	run.tick(1,vehicle,1,false)
	vehicle.position=Vector3(0,1,20)
	run.tick(1,vehicle,1,false)
	vehicle.position=Vector3(0,1,31)
	run.tick(1,vehicle,1,false)
	check(run.index==2,"ground-level shortcut rejected")
	vehicle.position=Vector3(0,3,31)
	run.tick(1,vehicle,1,false)
	check(run.index==3,"elevated gate accepted")
	check(is_equal_approx(run.markers[2].position.y,2.0),"elevated marker")
	await physics_frame
	await physics_frame
	var space:=map.get_world_3d().direct_space_state
	var query:=PhysicsRayQueryParameters3D.create(Vector3(0,6,35),Vector3(0,-1,35))
	var hit:=space.intersect_ray(query)
	check(not hit.is_empty() and absf(float(hit.get("position",Vector3.ZERO).y)-2.0)<0.05,"physical elevated bridge surface")
	var ramp_query:=PhysicsRayQueryParameters3D.create(Vector3(0,6,20),Vector3(0,-1,20))
	var ramp:=space.intersect_ray(ramp_query)
	check(not ramp.is_empty() and float(ramp.get("position",Vector3.ZERO).y)>0.8 and float(ramp.get("position",Vector3.ZERO).y)<1.2,"physical approach ramp")
	root.remove_child(map)
	map.queue_free()
	map=Node3D.new()
	root.add_child(map)
	TrackWorld.create(map,"precision_yard")
	vehicle=VehicleBody3D.new()
	map.add_child(vehicle)
	vehicle.freeze=true
	run=Run.new()
	map.add_child(run)
	run.setup("precision_yard")
	for i in range(2):
		vehicle.position=run.spec["points"][i]+Vector3.UP
		run.tick(1,vehicle,1,false)
	vehicle.position=run.spec["points"][2]+Vector3.UP
	vehicle.linear_velocity=Vector3(0,0,4)
	run.tick(2,vehicle,1,false)
	check(run.index==2 and run.gate_hold==0,"fast pass not parking")
	vehicle.linear_velocity=Vector3.ZERO
	run.tick(1,vehicle,1,false)
	check(run.index==2 and is_equal_approx(run.gate_hold,1),"partial dwell")
	vehicle.position+=Vector3(4,0,0)
	run.tick(0.5,vehicle,1,false)
	check(run.gate_hold==0,"leaving resets dwell")
	vehicle.position=run.spec["points"][2]+Vector3.UP
	run.tick(2,vehicle,1,false)
	check(run.index==3,"stationary docking accepted")
	for i in range(3,6):
		vehicle.position=run.spec["points"][i]+Vector3.UP
		run.tick(1,vehicle,1,false)
	check(not run.finished and run.index==5,"final parking mandatory")
	run.tick(2,vehicle,0.9,false)
	check(run.finished and run.stars==3,"final dwell completes trial")
	var records=Results.new()
	check(records.submit("precision_yard",run.elapsed,run.integrity),"new result")
	check(records.save_results("user://test_engineering.cfg"),"new record save")
	var restored=Results.new()
	restored.load_results("user://test_engineering.cfg")
	check(restored.records==records.records,"new record roundtrip")
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://test_engineering.cfg"))
	root.remove_child(map)
	map.queue_free()
	map=Node3D.new()
	root.add_child(map)
	TrackWorld.create(map,"ice_slalom")
	var model=Blueprint.new()
	model.starter()
	var car:=Factory.create(model)
	map.add_child(car)
	car.position=Vector3(0,1.6,38)
	for i in range(100):
		await physics_frame
		Surface.update(car)
	check(car.get_meta("surface","")=="ice" and car.get_meta("surface_contacts",0)>0,"actual wheel contact on ice")
	# New terminal gates require orientation throughout the stationary dwell.
	root.remove_child(map)
	map.queue_free()
	map=Node3D.new()
	root.add_child(map)
	TrackWorld.create(map,"freight_terminal")
	vehicle=VehicleBody3D.new()
	map.add_child(vehicle)
	vehicle.freeze=true
	run=Run.new()
	map.add_child(run)
	run.setup("freight_terminal")
	for i in range(2):
		vehicle.position=run.spec["points"][i]+Vector3.UP
		run.tick(1.0,vehicle,1.0,false)
	vehicle.position=run.spec["points"][2]+Vector3.UP
	vehicle.rotation.y=PI
	run.tick(3.0,vehicle,1.0,false)
	check(run.index==2 and run.gate_hold==0,"wrong heading rejected")
	vehicle.rotation=Vector3.ZERO
	run.tick(1.0,vehicle,1.0,false)
	check(run.gate_hold==1.0,"correct heading begins dwell")
	vehicle.rotation.z=deg_to_rad(45.0)
	run.tick(1.0,vehicle,1.0,false)
	check(run.gate_hold==0.0 and run.index==2,"tilt resets dwell")
	vehicle.rotation=Vector3.ZERO
	run.tick(2.0,vehicle,1.0,false)
	check(run.index==3,"aligned loading gate")
	check(is_equal_approx(run.markers[2].rotation.y,0.0),"arrow points to loading bay")
	for i in range(3,5):
		vehicle.position=run.spec["points"][i]+Vector3.UP
		run.tick(1.0,vehicle,1.0,false)
	vehicle.position=run.spec["points"][5]+Vector3.UP
	run.tick(3.0,vehicle,1.0,false)
	check(not run.finished,"wrong exit heading")
	vehicle.rotation.y=PI
	run.tick(3.0,vehicle,1.0,false)
	check(run.finished and run.stars==3,"aligned exit completes trial")
	check(Run.orientation_ok(Basis(Vector3.UP,deg_to_rad(19.0)),Tracks.gate("freight_terminal",2)),"inside heading tolerance")
	check(not Run.orientation_ok(Basis(Vector3.UP,deg_to_rad(21.0)),Tracks.gate("freight_terminal",2)),"outside heading tolerance")
	check(not Run.orientation_ok(Basis(Vector3.RIGHT,PI/2.0),{"heading":Vector3.BACK}),"vertical forward axis rejected")
	root.remove_child(map)
	map.queue_free()
	map=Node3D.new()
	root.add_child(map)
	TrackWorld.create(map,"hill_proving_ground")
	vehicle=VehicleBody3D.new()
	map.add_child(vehicle)
	vehicle.freeze=true
	run=Run.new()
	map.add_child(run)
	run.setup("hill_proving_ground")
	for i in range(2):
		vehicle.position=run.spec["points"][i]+Vector3.UP
		run.tick(1.0,vehicle,1.0,false)
	vehicle.position=Vector3(0,1,35)
	run.tick(2.0,vehicle,1.0,false)
	check(run.index==2,"summit shortcut rejected")
	vehicle.position=Vector3(0,3.6,35)
	vehicle.rotation.x=deg_to_rad(30.0)
	run.tick(2.0,vehicle,1.0,false)
	check(run.index==2,"unstable summit rejected")
	vehicle.rotation=Vector3.ZERO
	run.tick(2.0,vehicle,1.0,false)
	check(run.index==3,"stable summit accepted")
	await physics_frame
	await physics_frame
	space=map.get_world_3d().direct_space_state
	hit=space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0,8,35),Vector3(0,-1,35)))
	check(not hit.is_empty() and absf(float(hit.get("position",Vector3.ZERO).y)-3.0)<0.05,"three-metre physical summit")
	ramp=space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(0,8,20),Vector3(0,-1,20)))
	check(not ramp.is_empty() and absf(float(ramp.get("position",Vector3.ZERO).y)-1.5)<0.1,"physical hill slope")
	hit=space.intersect_ray(PhysicsRayQueryParameters3D.create(Vector3(5,8,65),Vector3(5,-1,65)))
	check(not hit.is_empty() and hit["collider"].get_meta("surface","")=="mud","mud patch contact")
	print("Engineering track failures: ",failures)
	quit(0 if failures==0 else 1)
