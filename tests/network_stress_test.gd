extends SceneTree
const Room=preload("res://scripts/network/room.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Codec=preload("res://scripts/network/snapshot_codec.gd")
const Visuals=preload("res://scripts/ui/part_visuals.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func until(condition:Callable,seconds:float=12.0)->bool:
	var deadline:=Time.get_ticks_msec()+roundi(seconds*1000)
	while Time.get_ticks_msec()<deadline:
		if condition.call():
			return true
		await create_timer(0.02).timeout
	return condition.call()
func run_test()->void:
	var v1:=Visuals.box(Vector3.ONE,Color.RED)
	var v2:=Visuals.box(Vector3.ONE,Color.BLUE)
	check(v1.mesh==v2.mesh and v1.material_override!=v2.material_override,"shared geometry, independent materials")
	v1.free()
	v2.free()
	var host:=Room.new()
	host.name="Host"
	root.add_child(host)
	if not host.host(26786,"Host"):
		quit(1)
		return
	var guests: Array[Node]=[]
	for i in range(3):
		var guest:=Room.new()
		guest.name="Stress"+str(i)
		root.add_child(guest)
		guests.append(guest)
		if not guest.join("127.0.0.1",26786,"Stress"+str(i)) or not await until(func():return guest.state=="Joined"):
			quit(1)
			return
	var model=Blueprint.new()
	model.starter()
	for y in range(1,7):
		for x in range(-2,3):
			for z in range(-2,3):
				if model.parts.size()<128 and not model.has_cell(Vector3i(x,y,z)):
					model.add(Vector3i(x,y,z),"block")
	check(model.parts.size()==128 and model.drive_error().is_empty(),"maximum size connected vehicle")
	host.publish(model)
	for guest in guests:
		guest.publish(model)
	if not await until(func():
		for peer in [host]+guests:
			if peer.players.size()!=4:
				return false
			for entry in peer.players.values():
				if entry["revision"]!=1:
					return false
		return true
	):
		quit(1)
		return
	if not host.start_drive():
		quit(1)
		return
	if not await until(func():
		for guest in guests:
			if not is_instance_valid(guest.drive) or guest.drive.last_tick<2:
				return false
		return true
	):
		quit(1)
		return
	var raw: Array=host.drive.snapshot()
	var packet:=Codec.encode(raw)
	var decoded:=Codec.decode(packet)
	check(not decoded.is_empty() and decoded["rows"].size()==4,"full four-player codec")
	if decoded.is_empty():
		quit(1)
		return
	check(decoded["rows"][0]["groups"][0]["parts"].size()==128,"maximum part list")
	check(decoded["rows"][0]["groups"][0]["pose"][0].distance_to(raw[0]["groups"][0]["pose"][0])<0.0001,"float pose fidelity")
	var original_size:=var_to_bytes(raw).size()
	check(packet.size()<original_size*0.65,"compact payload reduces serialized bytes")
	check(Codec.decode(packet.slice(0,packet.size()-1)).is_empty(),"truncated frame rejected")
	check(Codec.decode(packet+PackedByteArray([0])).is_empty(),"trailing data rejected")
	check(Codec.decode(PackedByteArray([5])).is_empty(),"excess roster rejected")
	var oversized:=PackedByteArray()
	oversized.resize(Codec.MAX_BYTES+1)
	check(Codec.decode(oversized).is_empty(),"oversized frame rejected")
	var initial_tick: int=host.snapshot_tick
	for i in range(120):
		for guest in guests:
			guest.submit_input(0.2,0,false,1.0/60)
		host.submit_input(0.2,0,false,1.0/60)
		await physics_frame
	for guest in guests:
		check(guest.drive.cars.size()==4 and guest.drive.last_tick>initial_tick and guest.invalid_snapshots==0,"four replicas continue receiving validated frames")
		check(guest.drive.buffer.frames.size()<=8,"bounded playback history")
	print("STRESS cars=4 parts_per_car=128 old_variant_bytes=",original_size," compact_bytes=",packet.size()," peak_bytes=",host.snapshot_peak_bytes," script_tick_us_ema=",host.physics_cost_us," encode_us_ema=",host.codec_cost_us," ticks=",host.snapshot_tick-initial_tick)
	host.stop_drive()
	for guest in guests:
		guest.close_room()
	host.close_room()
	print("Stress failures: ",failures)
	quit(0 if failures==0 else 1)
