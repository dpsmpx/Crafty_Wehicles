extends RefCounted
# Compact, independently decodable, little-endian snapshots. No object decoding.
const MAX_BYTES := 16384
const MAX_CARS := 4
const MAX_GROUPS := 5
const MAX_PARTS := 128
const MAX_WHEELS := 16
const MAX_DEBRIS := 8

static func put_vector(stream: StreamPeerBuffer, value: Vector3) -> void:
	stream.put_float(value.x)
	stream.put_float(value.y)
	stream.put_float(value.z)

static func put_pose(stream: StreamPeerBuffer, pose: Array) -> void:
	put_vector(stream,pose[0])
	var q: Quaternion=pose[1]
	for value in [q.x,q.y,q.z,q.w]:
		stream.put_float(value)

static func read_vector(stream: StreamPeerBuffer) -> Vector3:
	return Vector3(stream.get_float(),stream.get_float(),stream.get_float())

static func read_pose(stream: StreamPeerBuffer) -> Array:
	var point:=read_vector(stream)
	return [point,Quaternion(stream.get_float(),stream.get_float(),stream.get_float(),stream.get_float())]

static func encode(rows: Array) -> PackedByteArray:
	if rows.size()>MAX_CARS:
		return PackedByteArray()
	var stream:=StreamPeerBuffer.new()
	stream.put_u8(rows.size())
	for row in rows:
		var groups: Array=row["groups"]
		var links: Array=row["links"]
		var fragments: Array=row["debris"]
		if groups.is_empty() or groups.size()>MAX_GROUPS or links.size()!=groups.size()-1 or fragments.size()>MAX_DEBRIS:
			return PackedByteArray()
		stream.put_u32(row["id"])
		put_vector(stream,row["velocity"])
		stream.put_float(row["health"])
		stream.put_u8(int(row.get("gear",5))+1)
		stream.put_u8(groups.size())
		stream.put_u8(links.size())
		stream.put_u8(fragments.size())
		var total_parts:=0
		var total_wheels:=0
		for group in groups:
			var parts: Array=group["parts"]
			var wheels: Array=group["wheels"]
			total_parts+=parts.size()
			total_wheels+=wheels.size()
			if total_parts>MAX_PARTS or total_wheels>MAX_WHEELS:
				return PackedByteArray()
			put_pose(stream,group["pose"])
			stream.put_u8(parts.size())
			stream.put_u8(wheels.size())
			for part in parts:
				stream.put_u32(part)
			for wheel in wheels:
				stream.put_u32(wheel[0])
				put_pose(stream,[wheel[1],wheel[2]])
		for link in links:
			stream.put_u8(int(link["broken"]))
			stream.put_float(link["position"])
			stream.put_float(link["target"])
		for fragment in fragments:
			stream.put_u32(fragment[0])
			put_pose(stream,[fragment[1],fragment[2]])
	return stream.data_array if stream.get_size()<=MAX_BYTES else PackedByteArray()

static func decode(payload: PackedByteArray) -> Dictionary:
	if payload.is_empty() or payload.size()>MAX_BYTES:
		return {}
	var stream:=StreamPeerBuffer.new()
	stream.data_array=payload
	var count:=stream.get_u8()
	if count>MAX_CARS:
		return {}
	var rows: Array=[]
	for i in range(count):
		if stream.get_available_bytes()<24:
			return {}
		var id:=stream.get_u32()
		var velocity:=read_vector(stream)
		var hp:=stream.get_float()
		var gear:=stream.get_u8()-1
		var group_count:=stream.get_u8()
		var link_count:=stream.get_u8()
		var fragment_count:=stream.get_u8()
		if gear< -1 or gear>5 or id<1 or id>2147483647 or group_count<1 or group_count>MAX_GROUPS or link_count!=group_count-1 or fragment_count>MAX_DEBRIS:
			return {}
		var groups: Array=[]
		var total_parts:=0
		var total_wheels:=0
		for j in range(group_count):
			if stream.get_available_bytes()<30:
				return {}
			var pose:=read_pose(stream)
			var part_count:=stream.get_u8()
			var wheel_count:=stream.get_u8()
			total_parts+=part_count
			total_wheels+=wheel_count
			if total_parts>MAX_PARTS or total_wheels>MAX_WHEELS or stream.get_available_bytes()<4*part_count+32*wheel_count:
				return {}
			var parts: Array=[]
			var wheels: Array=[]
			for k in range(part_count):
				parts.append(stream.get_u32())
			for k in range(wheel_count):
				var part:=stream.get_u32()
				var wheel_pose:=read_pose(stream)
				wheels.append([part,wheel_pose[0],wheel_pose[1]])
			groups.append({"pose":pose,"parts":parts,"wheels":wheels})
		if stream.get_available_bytes()<9*link_count+32*fragment_count:
			return {}
		var links: Array=[]
		var debris: Array=[]
		for j in range(link_count):
			var broken:=stream.get_u8()
			if broken>1:
				return {}
			links.append({"broken":broken==1,"position":stream.get_float(),"target":stream.get_float()})
		for j in range(fragment_count):
			var part:=stream.get_u32()
			var fragment_pose:=read_pose(stream)
			debris.append([part,fragment_pose[0],fragment_pose[1]])
		rows.append({"id":id,"groups":groups,"velocity":velocity,"health":hp,"gear":gear,"links":links,"debris":debris})
	if stream.get_available_bytes()!=0:
		return {}
	return {"rows":rows}
