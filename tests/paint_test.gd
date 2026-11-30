extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Commands=preload("res://scripts/domain/build_commands.gd")
const Group=preload("res://scripts/domain/group_clipboard.gd")
const History=preload("res://scripts/domain/edit_history.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
const Batch=preload("res://scripts/ui/part_batch.gd")
const Paint=preload("res://scripts/domain/paint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Drive=preload("res://scripts/network/drive_world.gd")
const Protocol=preload("res://scripts/network/protocol.gd")
const Shared=preload("res://scripts/network/shared_build.gd")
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
	var history=History.new()
	check(Commands.paint(model,Vector3i(1,0,0),2,true),"mirror paint")
	check(model.parts[Vector3i(-1,0,0)]["paint"]==2,"mirror color")
	check(not Commands.paint(model,Vector3i(1,0,0),999,true),"invalid paint rejected")
	check(history.record(before,model.encode()) and history.undo(model) and model.encode()==before,"undo paint")
	check(history.redo(model) and model.parts[Vector3i(1,0,0)]["paint"]==2,"redo paint")
	var copy=Blueprint.new()
	check(copy.decode(JSON.parse_string(JSON.stringify(model.encode()))),"roundtrip")
	var invalid:Dictionary=model.encode()
	invalid["parts"][0]["paint"]=99
	check(not copy.decode(invalid) and copy.encode()==model.encode(),"transactional invalid paint")
	var legacy:Dictionary=before.duplicate(true)
	legacy["schema"]=3
	check(copy.decode(legacy) and copy.encode()==before,"legacy unpainted schema")
	var group=Group.new()
	check(group.copy_box(model,Vector3i(1,0,0),Vector3i(1,0,0))==1 and group.paste(copy,Vector3i(4,0,0)),"copy painted part")
	check(copy.parts[Vector3i(4,0,0)]["paint"]==2,"group color retained")
	var visual:=Visuals.part("cab",2)
	check(visual.get_child(0).material_override.albedo_color==Paint.COLORS[2],"dynamic visual color")
	visual.free()
	var batch:=Batch.new()
	root.add_child(batch)
	batch.sync({1:{"kind":"block","pose":Transform3D.IDENTITY},2:{"kind":"block","pose":Transform3D(Basis.IDENTITY,Vector3.RIGHT),"paint":2}})
	check(batch.batch_count()==5,"painted and default bodies/caps plus common marker")
	batch.queue_free()
	var cab:=Vector3i(0,1,0)
	model.paint_part(cab,3)
	var id:int=model.parts[cab]["id"]
	var shared=Shared.new()
	check(shared.setup(model.encode()),"shared setup")
	var op:=JSON.stringify({"type":"paint","cell":[0,1,0],"part":id,"paint":4})
	check(shared.apply(1,op,false) and shared.model.parts[cab]["paint"]==4,"shared paint authority")
	check(not shared.apply(1,op,false),"stale shared paint rejected")
	check(shared.apply(2,JSON.stringify({"type":"undo"}),true) and shared.model.parts[cab]["paint"]==3,"shared undo")
	var car:=Assembly.new()
	root.add_child(car)
	check(car.setup(model,Vector3(0,3,0)),"painted physical assembly")
	var body:VehicleBody3D=car.driver
	check(body.get_meta("runtime_parts")[id]["paint"]==3,"runtime paint")
	car.hit_part(body,id,10000.0)
	var found:=false
	for fragment in car.debris:
		if fragment.get_meta("part_id")==id:
			var mesh:Node3D=fragment.get_child(1)
			found=mesh.get_child(0).material_override.albedo_color==Paint.COLORS[3]
	check(found,"painted debris")
	car.queue_free()
	var replica:=Drive.new()
	root.add_child(replica)
	check(replica.setup({1:{"name":"Host","design":model.encode()}},false),"client replica")
	check(replica.part_paints[1][id]==3,"replica color metadata")
	check(Protocol.decode_blueprint(JSON.stringify(model.encode()))==model.encode(),"wire canonical paint")
	replica.queue_free()
	print("Paint failures: ",failures)
	quit(0 if failures==0 else 1)
