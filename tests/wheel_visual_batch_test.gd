extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Damage=preload("res://scripts/simulation/damage_state.gd")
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
	var body:=Factory.create(model)
	root.add_child(body)
	body.freeze=true
	var batch=body.get_node("WheelVisualBatch")
	check(batch.primitive_count==12,"four wheels retain all primitives")
	check(batch.buckets.size()<12,"cross-wheel draw reduction")
	var parts: Dictionary=body.get_meta("runtime_parts")
	var id: int=model.parts[Vector3i(-2,0,-1)]["id"]
	var entry: Dictionary=parts[id]
	var wheel: VehicleWheel3D=entry["wheel"]
	check(not entry["visual"].visible,"no duplicate wheel draw")
	# The dummy rendering server implements bulk buffer readback, not
	# individual transform getters (which always return identity).
	var original: Dictionary={}
	for key in batch.buckets:
		original[key]=batch.buckets[key]["node"].multimesh.buffer
	wheel.rotation.x=0.6
	wheel.position.y+=0.25
	batch.update_poses()
	var matched:=0
	for key in batch.buckets:
		var bucket: Dictionary=batch.buckets[key]
		var buffer: PackedFloat32Array=bucket["node"].multimesh.buffer
		var previous: PackedFloat32Array=original[key]
		check(buffer.size()==bucket["rows"].size()*12,"complete uploaded buffer")
		if buffer.size()!=bucket["rows"].size()*12:
			continue
		for i in range(bucket["rows"].size()):
			var row: Dictionary=bucket["rows"][i]
			var j:=i*12
			var actual:=Transform3D(Basis(Vector3(buffer[j],buffer[j+4],buffer[j+8]),Vector3(buffer[j+1],buffer[j+5],buffer[j+9]),Vector3(buffer[j+2],buffer[j+6],buffer[j+10])),Vector3(buffer[j+3],buffer[j+7],buffer[j+11]))
			var expected: Transform3D=row["wheel"].transform*row["pose"]
			check(actual.is_equal_approx(expected),"uploaded transform preserved")
			if row["wheel"]==wheel:
				check(buffer.slice(j,j+12)!=previous.slice(j,j+12),"moving wheel buffer changed")
				matched+=1
			else:
				check(buffer.slice(j,j+12)==previous.slice(j,j+12),"other wheels unchanged")
	check(matched==3,"all wheel meshes move")
	var damage=Damage.new()
	for part_id in parts:
		damage.register_part(part_id,parts[part_id]["kind"])
	body.remove_child(wheel)
	wheel.queue_free()
	parts.erase(id)
	Factory.refresh(body,damage)
	check(batch.primitive_count==9 and batch.wheels.size()==3,"damage invalidates wheel geometry")
	body.queue_free()
	print("Wheel visual batch failures: ",failures)
	quit(0 if failures==0 else 1)
