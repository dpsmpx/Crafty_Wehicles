extends RefCounted
# Build CVM5 geometry in the SAME world-space rest pose as CVL1.
# CVM4 layout plus per-vertex roughness, metallic, specular (float32 x3).
# Only opaque, indexed, solid-color triangles supported by the GLES probe.
# MultiMesh instances are expanded exactly once, not every physics tick.
var vertices:=PackedFloat32Array()
var materials:=PackedFloat32Array()
var indices:=PackedInt32Array()
var spans:=PackedInt32Array()
var ids:=PackedByteArray()
var pivots:=PackedFloat32Array([0,0,0,0,0,0,0,0])
var last_error:=""
const MAX_VERTICES:=1000000
const MAX_INDICES:=3000000

func collect_mesh(mesh:Mesh,mat:Material,pose:Transform3D,id:int)->void:
	if not last_error.is_empty():
		return
	var material:=mat as StandardMaterial3D
	if mesh==null or material==null or material.transparency!=BaseMaterial3D.TRANSPARENCY_DISABLED or material.albedo_texture!=null:
		last_error="unsupported material or mesh"
		return
	# Unsupported material features must not silently disappear in native mode.
	if material.shading_mode!=BaseMaterial3D.SHADING_MODE_PER_PIXEL or material.diffuse_mode!=BaseMaterial3D.DIFFUSE_BURLEY or material.specular_mode!=BaseMaterial3D.SPECULAR_SCHLICK_GGX or material.emission_enabled or material.normal_enabled or material.ao_enabled or material.rim_enabled or material.clearcoat_enabled or material.anisotropy_enabled or material.metallic_texture!=null or material.roughness_texture!=null or material.cull_mode!=BaseMaterial3D.CULL_BACK or material.vertex_color_use_as_albedo:
		last_error="unsupported material feature"
		return
	if not pose.is_finite() or absf(pose.basis.determinant())<0.00001:
		last_error="invalid geometry transform"
		return
	var normal_basis:=pose.basis.inverse().transposed()
	var mirrored:=pose.basis.determinant()<0.0
	var color:Color=material.albedo_color
	for s in range(mesh.get_surface_count()):
		if (mesh is ArrayMesh and (mesh as ArrayMesh).surface_get_primitive_type(s)!=Mesh.PRIMITIVE_TRIANGLES) or (not mesh is ArrayMesh and not mesh is BoxMesh and not mesh is CylinderMesh):
			last_error="unsupported primitive"
			return
		var arrays:Array=mesh.surface_get_arrays(s)
		var points:PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
		var normals:PackedVector3Array=arrays[Mesh.ARRAY_NORMAL]
		var uv:PackedVector2Array=arrays[Mesh.ARRAY_TEX_UV]
		var source:PackedInt32Array=arrays[Mesh.ARRAY_INDEX]
		var offset:=int(vertices.size()/12)
		if points.is_empty() or points.size()!=normals.size() or points.size()!=uv.size() or source.is_empty() or source.size()%3!=0 or offset+points.size()>MAX_VERTICES or indices.size()+source.size()>MAX_INDICES:
			last_error="invalid mesh arrays or budget"
			return
		for i in range(points.size()):
			var v:=pose*points[i]
			var n:= (normal_basis*normals[i]).normalized()
			if not v.is_finite() or not n.is_finite():
				last_error="invalid vertex"
				return
			vertices.append_array(PackedFloat32Array([v.x,v.y,v.z,n.x,n.y,n.z,color.r,color.g,color.b,color.a,uv[i].x,uv[i].y]))
			materials.append_array(PackedFloat32Array([material.roughness,material.metallic,material.metallic_specular]))
			ids.append(id)
		for index in source:
			if index<0 or index>=points.size():
				last_error="invalid mesh index"
				return
		for i in range(0,source.size(),3):
			indices.append(offset+source[i])
			indices.append(offset+source[i+2 if mirrored else i+1])
			indices.append(offset+source[i+1 if mirrored else i+2])
		spans.append(source.size())

func collect(node:Node3D,id:int,wheel_ids:Dictionary)->void:
	if not last_error.is_empty() or not node.visible or node.is_queued_for_deletion():
		return
	if node is VehicleWheel3D:
		if not wheel_ids.has(node.get_instance_id()):
			last_error="unknown wheel"
			return
		id=wheel_ids[node.get_instance_id()]
	if node is MeshInstance3D:
		collect_mesh(node.mesh,node.material_override,node.global_transform,id)
	elif node is MultiMeshInstance3D:
		var multi:MultiMesh=node.multimesh
		if multi==null or multi.transform_format!=MultiMesh.TRANSFORM_3D or multi.use_colors or multi.use_custom_data:
			last_error="unsupported instancing"
			return
		var count:=multi.instance_count if multi.visible_instance_count<0 else mini(multi.instance_count,multi.visible_instance_count)
		for i in range(count):
			collect_mesh(multi.mesh,node.material_override,node.global_transform*multi.get_instance_transform(i),id)
	for child in node.get_children():
		if child is Node3D:
			collect(child,id,wheel_ids)

func build(world:Node3D,body:VehicleBody3D,wheels:Array[Node3D])->PackedByteArray:
	# A fresh instance is required for every generation.
	if not is_instance_valid(world) or not is_instance_valid(body) or wheels.size()!=4 or not vertices.is_empty():
		last_error="invalid scene binding"
		return PackedByteArray()
	var wheel_ids:Dictionary={}
	for i in range(wheels.size()):
		var wheel:VehicleWheel3D=wheels[i]
		wheel_ids[wheel.get_instance_id()]=i+2
		var pos:=wheel.global_position
		pivots.append_array(PackedFloat32Array([pos.x,pos.y,pos.z,1.0 if wheel.use_as_steering else 0.0]))
	for child in world.get_children():
		if child is StaticBody3D or child is MeshInstance3D or child is MultiMeshInstance3D:
			collect(child,0,wheel_ids)
	var vehicle_first:=int(vertices.size()/12)
	collect(body,1,wheel_ids)
	if not last_error.is_empty() or vehicle_first==0 or vehicle_first>=int(vertices.size()/12):
		return PackedByteArray()
	var bytes:PackedByteArray="CVM5".to_ascii_buffer()
	bytes.resize(16)
	bytes.encode_u32(4,int(vertices.size()/12))
	bytes.encode_u32(8,indices.size())
	bytes.encode_u32(12,spans.size())
	bytes.append_array(vertices.to_byte_array())
	bytes.append_array(indices.to_byte_array())
	bytes.append_array(spans.to_byte_array())
	var trailer:=PackedByteArray()
	trailer.resize(4)
	trailer.encode_u32(0,vehicle_first)
	bytes.append_array(trailer)
	bytes.append_array(ids)
	bytes.append_array(pivots.to_byte_array())
	bytes.append_array(materials.to_byte_array())
	return bytes
