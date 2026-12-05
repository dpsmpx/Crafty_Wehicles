extends SceneTree
# Export the actual starter vehicle and proving ground, with all source mesh
# triangles. Physics is not part of this frozen renderer benchmark.
const Ground=preload("res://scripts/simulation/test_ground.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const PoseSource=preload("res://scripts/ui/native_pose_source.gd")
var vertices:=PackedFloat32Array()
var indices:=PackedInt32Array()
var surfaces:=0
var spans:=PackedInt32Array()
var failed:=false
const POSE_RATE:=120
const POSE_FRAMES:=481
var pose_nodes:Array[Node3D]=[]
var rest_poses:Array[Transform3D]=[]
var object_ids:=PackedByteArray()
# Object 0 = environment, 1 = chassis, 2..5 = starter wheels.
var pivots:=PackedFloat32Array([0,0,0,0,0,0,0,0])
func _initialize()->void:
	call_deferred("run")
func collect(node:Node3D, parent_pose:Transform3D, object_id:int=0)->void:
	var pose:=parent_pose*node.transform
	if node is VehicleWheel3D:
		object_id=int(pivots.size()/4)
		if object_id>=6:
			failed=true
			return
		pivots.append_array(PackedFloat32Array([pose.origin.x,pose.origin.y,pose.origin.z,1.0 if node.use_as_steering else 0.0]))
		pose_nodes.append(node)
		rest_poses.append(pose)
	if node is MeshInstance3D and node.visible:
		var mat: StandardMaterial3D=node.material_override
		if mat==null or mat.transparency!=BaseMaterial3D.TRANSPARENCY_DISABLED:
			failed=true
			return
		var color:=mat.albedo_color
		for surface in range(node.mesh.get_surface_count()):
			var arrays:Array=node.mesh.surface_get_arrays(surface)
			var points:PackedVector3Array=arrays[Mesh.ARRAY_VERTEX]
			var normals:PackedVector3Array=arrays[Mesh.ARRAY_NORMAL]
			var uv:PackedVector2Array=arrays[Mesh.ARRAY_TEX_UV]
			var source:PackedInt32Array=arrays[Mesh.ARRAY_INDEX]
			if points.is_empty() or points.size()!=normals.size() or points.size()!=uv.size() or source.is_empty() or source.size()%3!=0:
				failed=true
				return
			var offset:=int(vertices.size()/12)
			for i in range(points.size()):
				var v:=pose*points[i]
				var n:Vector3=(pose.basis.inverse().transposed()*normals[i]).normalized()
				vertices.append_array(PackedFloat32Array([v.x,v.y,v.z,n.x,n.y,n.z,color.r,color.g,color.b,color.a,uv[i].x,uv[i].y]))
				object_ids.append(object_id)
			# Baking a mirrored world basis must also reverse triangle winding.
			var mirrored:=pose.basis.determinant()<0.0
			for i in range(0,source.size(),3):
				indices.append(offset+source[i])
				indices.append(offset+source[i+2 if mirrored else i+1])
				indices.append(offset+source[i+1 if mirrored else i+2])
			spans.append(source.size())
			surfaces+=1
	for child in node.get_children():
		if child is Node3D and child.visible:
			collect(child,pose,object_id)
# Capture the same CVL1 packets that a future live sink will consume.
# CVP1 is a compact replay of their payloads, with no synthetic motion.
func capture_replay(body:VehicleBody3D)->bool:
	var source=PoseSource.new()
	if not source.bind_objects(pose_nodes,rest_poses,1):
		push_error(source.last_error)
		return false
	var file:=FileAccess.open("res://native_probe/assets/replay.bin",FileAccess.WRITE)
	var stream:=FileAccess.open("res://native_probe/assets/live_frames.bin",FileAccess.WRITE)
	if file==null or stream==null:
		return false
	file.store_buffer("CVP1".to_ascii_buffer())
	file.store_32(POSE_RATE)
	file.store_32(POSE_FRAMES)
	file.store_32(6)
	var start:=body.global_position
	var max_distance:=0.0
	for tick in range(POSE_FRAMES):
		if tick>0:
			await physics_frame
		var packet:PackedByteArray=source.capture()
		if packet.size()!=PoseSource.PACKET_BYTES:
			push_error("Native pose tick %d: %s"%[tick,source.last_error])
			file.close()
			stream.close()
			return false
		stream.store_buffer(packet)
		file.store_buffer(packet.slice(16))
		max_distance=maxf(max_distance,body.global_position.distance_to(start))
		Factory.apply_input(body,0.0 if tick<120 else 1.0,0.0 if tick<300 else 0.25,false,1.0,1.0/POSE_RATE)
	file.close()
	stream.close()
	print("Native physics replay: rate=",POSE_RATE," frames=",POSE_FRAMES," max_displacement=",max_distance)
	return max_distance>0.5

func run()->void:
	Engine.physics_ticks_per_second=POSE_RATE
	var world:=Node3D.new()
	root.add_child(world)
	Ground.create(world,false)
	var model=Blueprint.new()
	model.starter()
	var body:=Factory.create(model)
	body.position=Vector3(0,1.6,0)
	# Ground is static; capture it before adding the vehicle.
	collect(world,Transform3D.IDENTITY)
	var vehicle_first:=int(vertices.size()/12)
	world.add_child(body)
	# Godot's VehicleWheel3D uses a reflected world basis after its first
	# physics update (right, up, up.cross(right)). Bake that actual rest
	# transform and compare later frames to it, rather than editor identity.
	for i in range(4):
		await physics_frame
	pose_nodes.append(body)
	rest_poses.append(body.global_transform)
	collect(body,Transform3D.IDENTITY,1)
	for i in range(1,rest_poses.size()):
		print("Native rest wheel ",i," determinant=",rest_poses[i].basis.determinant())
	if vehicle_first<=0 or vehicle_first>=int(vertices.size()/12) or pivots.size()!=24 or object_ids.size()!=int(vertices.size()/12):
		failed=true
	if failed or vertices.size()<1200 or indices.size()<300 or model.parts.size()!=15:
		push_error("Native fixture export failed")
		quit(1)
		return
	var file:=FileAccess.open("res://native_probe/assets/fixture.bin",FileAccess.WRITE)
	if file==null:
		push_error("Native fixture cannot be written")
		quit(1)
		return
	file.store_buffer("CVM4".to_ascii_buffer())
	file.store_32(int(vertices.size()/12))
	file.store_32(indices.size())
	file.store_32(surfaces)
	file.store_buffer(vertices.to_byte_array())
	file.store_buffer(indices.to_byte_array())
	file.store_buffer(spans.to_byte_array())
	file.store_32(vehicle_first)
	file.store_buffer(object_ids)
	file.store_buffer(pivots.to_byte_array())
	file.close()
	print("Native fixture: vertices=",int(vertices.size()/12)," triangles=",int(indices.size()/3)," source_surfaces=",surfaces," vehicle_first=",vehicle_first," objects=",int(pivots.size()/4)," parts=15")
	if not await capture_replay(body):
		push_error("Native physics replay export failed")
		quit(1)
		return
	world.queue_free()
	quit(0)
