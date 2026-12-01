extends SceneTree
# Regression: wheels must use the original opaque child hierarchy, so the
# physics transform is applied once to tire, hub, spoke and tread together.
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Damage=preload("res://scripts/simulation/damage_state.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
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
	check(not body.has_node("WheelVisualBatch"),"no detached animated instances")
	var parts: Dictionary=body.get_meta("runtime_parts")
	var count:=0
	for entry in parts.values():
		var wheel: VehicleWheel3D=entry["wheel"]
		if not is_instance_valid(wheel):
			continue
		count+=1
		var visual: Node3D=entry["visual"]
		check(visual.get_parent()==wheel and visual.visible,"direct physical wheel visual")
		var reference:=Visuals.part(entry["kind"],entry["paint"])
		check(visual.get_child_count()==reference.get_child_count(),"original complete geometry")
		wheel.rotation.x=0.6
		wheel.position.y+=0.25
		for i in range(reference.get_child_count()):
			var actual: MeshInstance3D=visual.get_child(i)
			var expected: MeshInstance3D=reference.get_child(i)
			check(actual.mesh==expected.mesh and actual.transform.is_equal_approx(expected.transform),"original shape and local pose")
			check(actual.material_override.transparency==BaseMaterial3D.TRANSPARENCY_DISABLED,"opaque tire and hub")
			check(actual.material_override.albedo_color==expected.material_override.albedo_color,"original material")
			check(actual.global_transform.is_equal_approx(wheel.global_transform*visual.transform*expected.transform),"single wheel transform")
		reference.free()
	check(count==4,"all four physical wheels")
	var id: int=model.parts[Vector3i(-2,0,-1)]["id"]
	var removed: VehicleWheel3D=parts[id]["wheel"]
	var damage=Damage.new()
	for part_id in parts:
		damage.register_part(part_id,parts[part_id]["kind"])
	body.remove_child(removed)
	removed.queue_free()
	parts.erase(id)
	Factory.refresh(body,damage)
	check(body.get_meta("runtime_index")["wheels"].size()==3,"damage removes wheel from simulation")
	check(not removed.is_inside_tree(),"removed wheel owns no live visual")
	body.queue_free()
	print("Wheel visual regression failures: ",failures)
	quit(0 if failures==0 else 1)
