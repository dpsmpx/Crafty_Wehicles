extends RefCounted

# Exact instancing, not LOD: keep every triangle, transform, color and shadow.
# Only batch the immutable primitive visuals produced by the ground/wheel
# factories, never mutable lamps, turrets, markers or physics nodes.
static func batch_ground(parent: Node3D) -> int:
	var meshes: Array[MeshInstance3D]=[]
	for child in parent.get_children():
		if child is MeshInstance3D:
			meshes.append(child)
		elif child is StaticBody3D and child.has_meta("surface"):
			for node in child.get_children():
				if node is MeshInstance3D:
					meshes.append(node)
	return batch(parent,meshes)

static func batch_wheel(parent: Node3D) -> int:
	var meshes: Array[MeshInstance3D]=[]
	for child in parent.get_children():
		if child is MeshInstance3D:
			meshes.append(child)
	return batch(parent,meshes)

static func batch(parent: Node3D, meshes: Array[MeshInstance3D]) -> int:
	var groups: Dictionary={}
	for instance in meshes:
		var material: StandardMaterial3D=instance.material_override as StandardMaterial3D
		if material==null or instance.mesh==null:
			continue
		var key:=str(instance.mesh.get_instance_id())+":"+str(material.albedo_color)+":"+str(instance.cast_shadow)
		if not groups.has(key):
			groups[key]=[]
		groups[key].append(instance)
	var removed:=0
	for group in groups.values():
		if group.size()<2:
			continue
		var first: MeshInstance3D=group[0]
		var multi:=MultiMesh.new()
		multi.transform_format=MultiMesh.TRANSFORM_3D
		multi.mesh=first.mesh
		multi.instance_count=group.size()
		var bounds:=AABB()
		for i in range(group.size()):
			var instance: MeshInstance3D=group[i]
			# Parent-local transforms also work before the wheel enters the tree.
			var pose:=instance.transform
			if instance.get_parent()!=parent:
				pose=instance.get_parent().transform*pose
			multi.set_instance_transform(i,pose)
			var box:=pose*multi.mesh.get_aabb()
			bounds=box if i==0 else bounds.merge(box)
		multi.custom_aabb=bounds.grow(0.01)
		var merged:=MultiMeshInstance3D.new()
		merged.multimesh=multi
		merged.material_override=first.material_override
		merged.cast_shadow=first.cast_shadow
		parent.add_child(merged)
		for instance in group:
			instance.get_parent().remove_child(instance)
			instance.free()
		removed+=group.size()-1
	return removed
