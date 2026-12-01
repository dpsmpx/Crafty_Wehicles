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
	wheel.rotation.x=0.6
	batch.update_poses()
	var matched:=0
	for bucket in batch.buckets.values():
		for i in range(bucket["rows"].size()):
			var row: Dictionary=bucket["rows"][i]
			if row["wheel"]==wheel:
				var actual: Transform3D=bucket["node"].multimesh.get_instance_transform(i)
				var expected: Transform3D=wheel.transform*row["pose"]
				check(actual.is_equal_approx(expected),"animated transform preserved")
				matched+=1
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
