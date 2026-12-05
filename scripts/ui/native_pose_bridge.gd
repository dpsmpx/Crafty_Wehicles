extends RefCounted
# Optional native renderer bridge. The stock renderer remains authoritative
# on unsupported scenes; never change physics or gameplay on failure.
const PoseSource=preload("res://scripts/ui/native_pose_source.gd")
const NATIVE_CLASS="CVNativePoseBridge"
const ScenePacket=preload("res://scripts/ui/native_scene_packet.gd")
var sink:Object
var source=PoseSource.new()
var body_id:=0
var ticks:=0
var generation:=0
var state:="unavailable"
var last_sequence:=-1
var geometry_vertices:=0
var geometry_triangles:=0
var last_error:=""

func available()->bool:
	return ClassDB.class_exists(NATIVE_CLASS)

func reset()->void:
	sink=null
	source=PoseSource.new()
	body_id=0
	ticks=0
	last_sequence=-1
	geometry_vertices=0
	geometry_triangles=0
	last_error=""
	state="idle" if available() else "unavailable"

func invalidate(next_state:String,error:String)->void:
	sink=null
	state=next_state
	last_error=error
	last_sequence=-1
	geometry_vertices=0
	geometry_triangles=0

func step(body:VehicleBody3D,world:Node3D)->void:
	if not available() or not is_instance_valid(body):
		return
	if body.get_instance_id()!=body_id:
		reset()
		body_id=body.get_instance_id()
	if state=="unsupported" or state=="failed":
		return
	var wheels:Array[Node3D]=[]
	for child in body.get_children():
		if child is VehicleWheel3D and not child.is_queued_for_deletion():
			wheels.append(child)
	if wheels.size()!=4 or body.get_meta("runtime_parts",{}).size()!=15:
		invalidate("unsupported","vehicle topology changed")
		return
	if sink==null:
		ticks+=1
		if ticks<4:
			return
		var objects:Array[Node3D]=[body]
		objects.append_array(wheels)
		var rest:Array[Transform3D]=[]
		for node in objects:
			rest.append(node.global_transform)
		generation+=1
		sink=ClassDB.instantiate(NATIVE_CLASS)
		if sink==null or not source.bind_objects(objects,rest,generation) or not sink.call("begin_generation",generation):
			sink=null
			state="failed"
			return
		var geometry=ScenePacket.new()
		var bytes:PackedByteArray=geometry.build(world,body,wheels)
		if bytes.is_empty() or not sink.call("set_geometry",generation,bytes):
			last_error=geometry.last_error if not geometry.last_error.is_empty() else "native geometry rejected"
			sink=null
			state="unsupported"
			return
		geometry_vertices=int(sink.call("geometry_vertices"))
		geometry_triangles=int(sink.call("geometry_triangles"))
		state="streaming"
	var packet:PackedByteArray=source.capture()
	if packet.is_empty() or not sink.call("submit_packet",packet):
		invalidate("failed",source.last_error if not source.last_error.is_empty() else "native pose rejected")
		return
	last_sequence=int(sink.call("latest_sequence"))

func latest_payload()->PackedByteArray:
	return sink.call("latest_payload") if is_instance_valid(sink) else PackedByteArray()

# Explicit Android diagnostic only. Never change stock viewport state.
func request_preview(size:Vector2i,eye:Vector3,target:Vector3,batch:bool=false,shared:bool=false)->bool:
	if state!="streaming" or not is_instance_valid(sink):
		return false
	if shared:
		if OS.get_name()!="Android" or RenderingServer.get_current_rendering_method()!="gl_compatibility":
			return false
		RenderingServer.call_on_render_thread(Callable(sink,"capture_host_context"))
		RenderingServer.force_sync()
		return bool(sink.call("request_shared",size.x,size.y,eye,target))
	return bool(sink.call("request_batch" if batch else "request_preview",size.x,size.y,eye,target))

func preview_state()->int:
	return int(sink.call("preview_state")) if is_instance_valid(sink) else 0

func preview_message()->String:
	return str(sink.call("preview_message")) if is_instance_valid(sink) else "scene released"

func take_preview()->PackedByteArray:
	return sink.call("take_preview") if is_instance_valid(sink) else PackedByteArray()

func start_stream(size:Vector2i,eye:Vector3,target:Vector3)->bool:
	if state!="streaming" or not is_instance_valid(sink) or OS.get_name()!="Android" or RenderingServer.get_current_rendering_method()!="gl_compatibility":
		return false
	RenderingServer.call_on_render_thread(Callable(sink,"capture_host_context"))
	RenderingServer.force_sync()
	return bool(sink.call("start_stream",size.x,size.y,eye,target))
