extends RefCounted
# Optional telemetry-only GDExtension bridge. The stock renderer remains
# authoritative; never hide meshes, alter physics or change gameplay on failure.
const PoseSource=preload("res://scripts/ui/native_pose_source.gd")
const NATIVE_CLASS="CVNativePoseBridge"
var sink:Object
var source=PoseSource.new()
var body_id:=0
var ticks:=0
var generation:=0
var state:="unavailable"
var last_sequence:=-1

func available()->bool:
	return ClassDB.class_exists(NATIVE_CLASS)

func reset()->void:
	sink=null
	source=PoseSource.new()
	body_id=0
	ticks=0
	last_sequence=-1
	state="idle" if available() else "unavailable"

func step(body:VehicleBody3D)->void:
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
		sink=null
		state="unsupported"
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
		state="streaming"
	var packet:PackedByteArray=source.capture()
	if packet.is_empty() or not sink.call("submit_packet",packet):
		sink=null
		state="failed"
		last_sequence=-1
		return
	last_sequence=int(sink.call("latest_sequence"))

func latest_payload()->PackedByteArray:
	return sink.call("latest_payload") if is_instance_valid(sink) else PackedByteArray()
