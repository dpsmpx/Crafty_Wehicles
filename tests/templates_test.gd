extends SceneTree
const Templates=preload("res://scripts/domain/templates.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const DriveWorld=preload("res://scripts/network/drive_world.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(Templates.SPECS.size()==15,"15 templates")
	check(Templates.create("unknown")==null,"unknown template")
	for id in Templates.SPECS:
		var model=Templates.create(id)
		check(model!=null,"valid template "+id)
		if model==null:
			continue
		var copy=Blueprint.new()
		check(copy.decode(model.encode()) and copy.drive_error().is_empty(),"roundtrip "+id)
		var data:Dictionary=Templates.describe(model)
		check(data["parts"]==model.parts.size() and data["mass"]>0 and data["power"]>0,"statistics "+id)
		check(DriveWorld.eligible(model.encode()),"network bounds "+id)
		var car:=Assembly.new()
		root.add_child(car)
		check(car.setup(model,Vector3(0,3,0)),"physical assembly "+id)
		if is_instance_valid(car.driver):
			check(car.bodies.size()==data["groups"],"cluster count "+id)
			car.apply_input(0.5,0,false,1.0/60)
			await physics_frame
		root.remove_child(car)
		car.queue_free()
	check(Templates.permitted("starter",0,true),"starter accessible")
	check(not Templates.permitted("rover",0,true) and Templates.permitted("rover",4,true),"track unlock enforced")
	check(not Templates.permitted("siege",0,true) and Templates.permitted("siege",4,true),"part unlock enforced")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.settings.career=false
	var before:Dictionary=session.model.encode()
	check(session.load_template("rover") and session.selected_track=="marsh","library load")
	session.undo_edit()
	check(session.model.encode()==before,"template replacement undo")
	session.settings.career=true
	check(not session.load_template("unknown"),"unknown rejected")
	session.settings.career=false
	session.show_vehicle_library()
	await process_frame
	session.queue_free()
	print("Template failures: ",failures)
	quit(0 if failures==0 else 1)
