extends Node3D
# Static chassis renderer adapter. Same triangles and material parameters,
# combined by material even when primitive mesh sizes differ. All collision
# shapes and runtime part ownership stay with the original physics assembly.
const Packet=preload("res://scripts/ui/mesh_packet.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
var buckets: Dictionary={}
var primitive_count:=0
var rebuild_count:=0
var triangle_count:=0

func sync(records: Dictionary) -> void:
	var groups:=Packet.collect(records)
	for key in buckets.keys():
		if not groups.has(key):
			var old: Node3D=buckets[key]["node"]
			remove_child(old)
			old.queue_free()
			buckets.erase(key)
	primitive_count=0
	triangle_count=0
	for key in groups:
		var group: Dictionary=groups[key]
		var rows: Array=group["rows"]
		primitive_count+=rows.size()
		if not buckets.has(key) or buckets[key]["rows"]!=rows:
			var arrays:=Packet.pack(rows)
			var mesh:=ArrayMesh.new()
			mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
			var node: MeshInstance3D
			if buckets.has(key):
				node=buckets[key]["node"]
			else:
				node=MeshInstance3D.new()
				node.material_override=Visuals.material(group["color"])
				node.cast_shadow=group["shadow"]
				add_child(node)
			node.mesh=mesh
			var vertices: PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
			var indices: PackedInt32Array=arrays[Mesh.ARRAY_INDEX]
			var triangles:=int(indices.size()/3) if not indices.is_empty() else int(vertices.size()/3)
			buckets[key]={"node":node,"rows":rows,"triangles":triangles}
			rebuild_count+=1
		triangle_count+=int(buckets[key]["triangles"])

func batch_count() -> int:
	return buckets.size()
