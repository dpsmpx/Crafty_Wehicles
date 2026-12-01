extends SceneTree
const Packet=preload("res://scripts/ui/mesh_packet.gd")
const Baked=preload("res://scripts/ui/baked_chassis.gd")
const Parts=preload("res://scripts/ui/part_batch.gd")
const Orientation=preload("res://scripts/domain/orientation.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var records: Dictionary={}
	for i in range(24):
		records[i]={"kind":"block" if i%2==0 else "beam_3","paint":i%3,"pose":Transform3D(Orientation.basis(i),Vector3(i*4,1,2))}
	var groups:=Packet.collect(records)
	var total_triangles:=0
	var total_primitives:=0
	for group in groups.values():
		var arrays:=Packet.pack(group["rows"])
		var vertices: PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
		var normals: PackedVector3Array=arrays[Mesh.ARRAY_NORMAL]
		var uvs: PackedVector2Array=arrays[Mesh.ARRAY_TEX_UV]
		var indices: PackedInt32Array=arrays[Mesh.ARRAY_INDEX]
		var vertex_offset:=0
		var index_offset:=0
		for row in group["rows"]:
			var mesh: Mesh=row["mesh"]
			var pose: Transform3D=row["pose"]
			var original: Array=mesh.surface_get_arrays(0)
			var source_vertices: PackedVector3Array=original[Mesh.ARRAY_VERTEX]
			var source_normals: PackedVector3Array=original[Mesh.ARRAY_NORMAL]
			var source_uvs: PackedVector2Array=original[Mesh.ARRAY_TEX_UV]
			var source_indices: PackedInt32Array=original[Mesh.ARRAY_INDEX]
			for i in range(source_vertices.size()):
				check(vertices[vertex_offset+i].is_equal_approx(pose*source_vertices[i]),"exact vertex")
				check(normals[vertex_offset+i].is_equal_approx(pose.basis*source_normals[i]),"exact normal")
				check(uvs[vertex_offset+i].is_equal_approx(source_uvs[i]),"exact UV")
			for i in range(source_indices.size()):
				check(indices[index_offset+i]==source_indices[i]+vertex_offset,"exact winding and connectivity")
			vertex_offset+=source_vertices.size()
			index_offset+=source_indices.size()
			total_primitives+=1
		check(vertices.size()==vertex_offset and indices.size()==index_offset,"no missing or added geometry")
		total_triangles+=int(index_offset/3)
	var baked:=Baked.new()
	root.add_child(baked)
	baked.sync(records)
	check(baked.primitive_count==total_primitives and baked.triangle_count==total_triangles,"render mesh retains exact primitive and triangle counts")
	var old:=Parts.new()
	root.add_child(old)
	old.sync(records)
	check(baked.batch_count()<=old.batch_count(),"material grouping never increases batches")
	var rebuilds:=baked.rebuild_count
	baked.sync(records)
	check(baked.rebuild_count==rebuilds,"unchanged chassis does not repack")
	records.erase(0)
	baked.sync(records)
	check(baked.primitive_count<total_primitives and baked.triangle_count<total_triangles,"removed part invalidates mesh")
	baked.queue_free()
	old.queue_free()
	print("Baked chassis failures: ",failures)
	quit(0 if failures==0 else 1)
