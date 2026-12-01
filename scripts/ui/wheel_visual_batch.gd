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
		var buffer:=PackedFloat32Array()
		buffer.resize(data["rows"].size()*12)
		buckets[key]={"node":node,"rows":data["rows"],"buffer":buffer,"mesh_bounds":multi.mesh.get_aabb()}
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
		var buffer: PackedFloat32Array=bucket["buffer"]
		var mesh_bounds: AABB=bucket["mesh_bounds"]
		for i in range(bucket["rows"].size()):
			var row: Dictionary=bucket["rows"][i]
			var wheel: VehicleWheel3D=row["wheel"]
			var pose: Transform3D=pose_cache[wheel.get_instance_id()]*row["pose"]
			# Godot MultiMesh TRANSFORM_3D buffer: three rows of a 3x4 matrix.
			var offset:=i*12
			buffer[offset]=pose.basis.x.x
			buffer[offset+1]=pose.basis.y.x
			buffer[offset+2]=pose.basis.z.x
			buffer[offset+3]=pose.origin.x
			buffer[offset+4]=pose.basis.x.y
			buffer[offset+5]=pose.basis.y.y
			buffer[offset+6]=pose.basis.z.y
			buffer[offset+7]=pose.origin.y
			buffer[offset+8]=pose.basis.x.z
			buffer[offset+9]=pose.basis.y.z
			buffer[offset+10]=pose.basis.z.z
			buffer[offset+11]=pose.origin.z
			var box:=pose*mesh_bounds
			bounds=box if i==0 else bounds.merge(box)
		bucket["buffer"]=buffer
		multi.buffer=buffer
		multi.custom_aabb=bounds.grow(0.01)
	dirty=false

func _process(_delta: float) -> void:
	update_poses()
