extends RefCounted
# First hybrid bridge contract, scoped to the six objects in the starter fixture.
# CVL1: little-endian magic, generation, sequence, object count, six mat4.
const OBJECT_COUNT:=6
const PACKET_BYTES:=16+OBJECT_COUNT*64
var nodes:Array[Node3D]=[]
var inverse_rest:Array[Transform3D]=[]
var generation:=0
var sequence:=0
var last_error:=""

func bind_objects(objects:Array[Node3D],rest:Array[Transform3D],epoch:int)->bool:
	nodes.clear()
	inverse_rest.clear()
	generation=0
	sequence=0
	last_error=""
	if objects.size()!=OBJECT_COUNT-1 or rest.size()!=objects.size() or epoch<=0 or epoch>0xffffffff:
		last_error="invalid object binding"
		return false
	for i in range(objects.size()):
		if not is_instance_valid(objects[i]) or not rest[i].is_finite() or absf(rest[i].basis.determinant())<0.99:
			last_error="invalid rest pose %d"%i
			return false
		inverse_rest.append(rest[i].affine_inverse())
	nodes.assign(objects)
	generation=epoch
	return true

static func rigid(pose:Transform3D)->bool:
	if not pose.is_finite() or absf(pose.basis.determinant()-1.0)>0.02:
		return false
	var b:=pose.basis
	if maxf(absf(pose.origin.x),maxf(absf(pose.origin.y),absf(pose.origin.z)))>10000.0:
		return false
	for v in [b.x,b.y,b.z]:
		if absf(v.length_squared()-1.0)>0.01:
			return false
	return absf(b.x.dot(b.y))<=0.01 and absf(b.x.dot(b.z))<=0.01 and absf(b.y.dot(b.z))<=0.01

static func append_matrix(out:PackedFloat32Array,pose:Transform3D)->void:
	var b:=pose.basis
	var p:=pose.origin
	out.append_array(PackedFloat32Array([b.x.x,b.x.y,b.x.z,0,b.y.x,b.y.y,b.y.z,0,b.z.x,b.z.y,b.z.z,0,p.x,p.y,p.z,1]))

func capture()->PackedByteArray:
	last_error=""
	if generation==0 or sequence>=0xffffffff:
		last_error="unbound or exhausted generation"
		return PackedByteArray()
	var frame:=PackedFloat32Array()
	append_matrix(frame,Transform3D.IDENTITY)
	for i in range(nodes.size()):
		if not is_instance_valid(nodes[i]) or not nodes[i].is_inside_tree():
			last_error="missing object %d"%i
			return PackedByteArray()
		var pose:=nodes[i].global_transform*inverse_rest[i]
		if not rigid(pose):
			last_error="non-rigid delta object %d determinant %.6f"%[i+1,pose.basis.determinant()]
			return PackedByteArray()
		append_matrix(frame,pose)
	var packet:=PackedByteArray()
	packet.resize(16)
	packet[0]=67
	packet[1]=86
	packet[2]=76
	packet[3]=49
	packet.encode_u32(4,generation)
	packet.encode_u32(8,sequence)
	packet.encode_u32(12,OBJECT_COUNT)
	packet.append_array(frame.to_byte_array())
	sequence+=1
	return packet
