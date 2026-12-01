extends Node3D
# A wheel still has its original physics node and complete visual geometry.
# Batch equal primitives across wheels on the same rigid chassis; no LOD.
const Parts=preload("res://scripts/ui/part_batch.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
var buckets: Dictionary={}
var primitive_count:=0
var dirty:=true
var pose_cache: Dictionary={}
var wheels: Array[VehicleWheel3D]=[]

func rebuild(parts: Dictionary) -> void:
	for child in get_children():
		remove_child(child)
		child.queue_free()
	buckets.clear()
	pose_cache.clear()
	wheels.clear()
	primitive_count=0
	var groups: Dictionary={}
	var ids:=parts.keys()
	ids.sort()
	for id in ids:
		var entry: Dictionary=parts[id]
		var wheel: VehicleWheel3D=entry["wheel"]
		if not is_instance_valid(wheel):
			continue
		wheels.append(wheel)
		var visual: Node3D=entry["visual"]
		# The original visual remains owned by the wheel and is removed with it.
		visual.hide()
		for primitive in Parts.describe(entry["kind"],entry.get("paint",0)):
			var mesh: Mesh=primitive["mesh"]
			var color: Color=primitive["color"]
			var key:=str(mesh.get_instance_id())+":"+str(color)+":"+str(primitive["shadow"])
			if not groups.has(key):
				groups[key]={"mesh":mesh,"color":color,"shadow":primitive["shadow"],"rows":[]}
			groups[key]["rows"].append({"wheel":wheel,"pose":visual.transform*primitive["pose"]})
			primitive_count+=1
	for key in groups:
		var data: Dictionary=groups[key]
		var node:=MultiMeshInstance3D.new()
		var multi:=MultiMesh.new()
		multi.transform_format=MultiMesh.TRANSFORM_3D
		multi.mesh=data["mesh"]
		multi.instance_count=data["rows"].size()
		node.multimesh=multi
		node.material_override=Visuals.material(data["color"])
		node.cast_shadow=data["shadow"]
		add_child(node)
		buckets[key]={"node":node,"rows":data["rows"]}
	dirty=true
	set_process(not wheels.is_empty())
	update_poses()

func update_poses() -> void:
	var changed:=dirty
	for wheel in wheels:
		if not is_instance_valid(wheel):
			# Topology updates are synchronous with damage; guard teardown too.
			return
		var pose:=wheel.transform
		var id:=wheel.get_instance_id()
		if not pose_cache.has(id) or pose_cache[id]!=pose:
			changed=true
			pose_cache[id]=pose
	if not changed:
		return
	for bucket in buckets.values():
		var node: MultiMeshInstance3D=bucket["node"]
		var multi:=node.multimesh
		var bounds:=AABB()
		for i in range(bucket["rows"].size()):
			var row: Dictionary=bucket["rows"][i]
			var wheel: VehicleWheel3D=row["wheel"]
			var pose: Transform3D=pose_cache[wheel.get_instance_id()]*row["pose"]
			multi.set_instance_transform(i,pose)
			var box:=pose*multi.mesh.get_aabb()
			bounds=box if i==0 else bounds.merge(box)
		multi.custom_aabb=bounds.grow(0.01)
	dirty=false

func _process(_delta: float) -> void:
	update_poses()
