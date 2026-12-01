extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Config=preload("res://scripts/domain/wheel_config.gd")
const Commands=preload("res://scripts/domain/build_commands.gd")
const Group=preload("res://scripts/domain/group_clipboard.gd")
const History=preload("res://scripts/domain/edit_history.gd")
const Shared=preload("res://scripts/network/shared_build.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Protocol=preload("res://scripts/network/protocol.gd")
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
	var before:Dictionary=model.encode()
	var steering:=Vector3i(2,0,1)
	var driven:=Vector3i(2,0,-1)
	check(Commands.tune_wheel(model,steering,{"spring":125,"travel":120,"damping":110,"grip":110,"steering":-75,"brake":80},true),"mirror tuning")
	check(model.parts[Vector3i(-2,0,1)]["wheel_config"]==model.parts[steering]["wheel_config"],"mirrored settings")
	check(Commands.tune_wheel(model,driven,{"drive":50,"brake":0},false),"individual traction")
	check(not Commands.tune_wheel(model,Vector3i.ZERO,{"spring":120},true),"non-wheel rejected")
	check(Config.normalize({"steering":151}).is_empty() and Config.normalize({"spring":NAN}).is_empty() and Config.normalize({"grip":99.5}).is_empty() and Config.normalize({"unknown":1}).is_empty(),"invalid settings")
	var history=History.new()
	check(history.record(before,model.encode()) and history.undo(model) and model.encode()==before,"undo tuning")
	check(history.redo(model),"redo tuning")
	var copy=Blueprint.new()
	check(copy.decode(JSON.parse_string(JSON.stringify(model.encode()))) and copy.encode()==model.encode(),"schema roundtrip")
	var invalid:Dictionary=model.encode()
	for row in invalid["parts"]:
		if row.has("wheel_config"):
			row["wheel_config"]["travel"]=1000
			break
	check(not copy.decode(invalid) and copy.encode()==model.encode(),"atomic invalid decode")
	var legacy:Dictionary=before.duplicate(true)
	legacy["schema"]=5
	check(copy.decode(legacy) and copy.encode()==before,"legacy defaults")
	var group=Group.new()
	check(group.copy_box(model,steering,steering)==1 and group.paste(copy,Vector3i(4,0,1)),"copy tuned wheel")
	check(copy.parts[Vector3i(4,0,1)]["wheel_config"]["spring"]==125,"copied tuning")
	var shared=Shared.new()
	check(shared.setup(model.encode()),"shared setup")
	var id:int=model.parts[steering]["id"]
	var op:=JSON.stringify({"type":"wheel_config","cell":[2,0,1],"part":id,"config":{"spring":90},"mirror":true})
	check(shared.apply(1,op,false) and shared.model.parts[Vector3i(-2,0,1)]["wheel_config"]["spring"]==90,"host validated mirror")
	check(not shared.apply(1,op,false),"stale rejected")
	check(Protocol.decode_blueprint(JSON.stringify(model.encode()))==model.encode(),"canonical network design")
	var body:=Factory.create(model)
	var entries:Dictionary=body.get_meta("runtime_parts")
	var wheel:VehicleWheel3D=entries[id]["wheel"]
	var traction:VehicleWheel3D=entries[model.parts[driven]["id"]]["wheel"]
	var normal:VehicleWheel3D=entries[model.parts[Vector3i(-2,0,-1)]["id"]]["wheel"]
	check(is_equal_approx(wheel.suspension_stiffness,37.5) and is_equal_approx(wheel.suspension_travel,0.288),"physical spring and travel")
	check(is_equal_approx(wheel.damping_compression,0.935) and is_equal_approx(wheel.wheel_friction_slip,2.75),"physical damping and grip")
	for i in range(12):
		Factory.apply_input(body,1,1,false)
	check(is_equal_approx(wheel.steering,-0.36) and is_equal_approx(traction.engine_force,325) and is_equal_approx(normal.engine_force,650),"independent steer and drive")
	Factory.apply_input(body,1,0,true)
	check(is_zero_approx(traction.engine_force) and is_zero_approx(traction.brake) and is_equal_approx(wheel.brake,28) and is_equal_approx(normal.brake,35),"independent brake")
	body.free()
	check(model.configure_wheel(steering,{}) and not model.parts[steering].has("wheel_config"),"factory reset canonical")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.cursor=steering
	session.show_wheel_setup()
	await process_frame
	session.queue_free()
	print("Wheel tuning failures: ",failures)
	quit(0 if failures==0 else 1)
