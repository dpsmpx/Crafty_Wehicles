extends SceneTree
const Batch=preload("res://scripts/ui/part_batch.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Damage=preload("res://scripts/simulation/damage_state.gd")
const Orientation=preload("res://scripts/domain/orientation.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var batch:=Batch.new()
	root.add_child(batch)
	var records:Dictionary={}
	for i in range(128):
		records[i+1]={"kind":"block","pose":Transform3D(Orientation.basis(i%24),Vector3(i%16,0,i/16))}
	batch.sync(records)
	check(batch.primitive_count==384 and batch.batch_count()==3,"128 blocks: three batches for 384 primitives")
	var rebuilds:int=batch.rebuild_count
	batch.sync(records)
	check(batch.rebuild_count==rebuilds,"identical sync does not rebuild")
	var node:MultiMeshInstance3D=batch.buckets.values()[0]["node"]
	check(node.multimesh.instance_count==128,"all instances retained")
	check(node.multimesh.custom_aabb.size.x>=15,"batch bounds include far instances")
	records.erase(1)
	batch.sync(records)
	check(batch.primitive_count==381 and batch.batch_count()==3,"remove instance")
	check(batch.rebuild_count==rebuilds+3,"only changed buckets rebuilt")
	records[129]={"kind":"turret","pose":Transform3D(Basis.IDENTITY,Vector3(0,2,0))}
	batch.sync(records)
	check(batch.primitive_count>381,"nested weapon visuals included in editor")
	check(not Batch.runtime_batchable("turret") and not Batch.runtime_batchable("lamp") and not Batch.runtime_batchable("wheel_drive"),"dynamic exclusions")
	batch.sync({})
	check(batch.batch_count()==0 and batch.get_child_count()==0,"empty sync removes batches")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	var cached:=Visuals.box(Vector3(1.02,1.02,1.02),Color.WHITE)
	var size:Vector3=cached.mesh.size
	session.kind="beam_3"
	session.update_ghost()
	check(cached.mesh.size==size and session.cursor_node.mesh!=cached.mesh and session.mirror_cursor.mesh!=cached.mesh,"cursor mesh isolated from shared cache")
	cached.free()
	check(session.preview.batch_count()<session.preview.primitive_count,"editor batching")
	session.start_test()
	await process_frame
	check(session.driving and is_instance_valid(session.vehicle),"physical session")
	if is_instance_valid(session.vehicle):
		var car:Node3D=session.assembly
		var body:VehicleBody3D=session.vehicle
		var physical:Node3D=body.get_node("StaticVisualBatch")
		var before:int=physical.primitive_count
		var id:int=session.model.parts[Vector3i(0,1,0)]["id"]
		car.hit_part(body,id,10000.0)
		check(physical.primitive_count<before,"physical damage removes batch geometry")
	session.show_editor()
	await process_frame
	check(session.preview.primitive_count>0,"editor restoration")
	session.queue_free()
	batch.queue_free()
	print("Batch failures: ",failures)
	quit(0 if failures==0 else 1)
