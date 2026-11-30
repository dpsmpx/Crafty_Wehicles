extends SceneTree
const Discovery = preload("res://scripts/network/discovery.gd")
const Buffer = preload("res://scripts/network/snapshot_buffer.gd")
const Room = preload("res://scripts/network/room.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	var b = Buffer.new()
	check(b.push(1,{1:{"value":1}},100),"first frame")
	check(b.push(2,{1:{"value":2}},167),"second frame")
	check(b.push(4,{1:{"value":4}},320),"loss gap")
	check(not b.push(3,{},330),"late frame rejected")
	check(is_equal_approx(b.loss_percent(),25.0),"loss estimate")
	var sample: Dictionary = b.advance(0.1)
	check(sample["alpha"]>=0 and sample["alpha"]<=1,"bounded interpolation")
	for i in range(100):
		sample = b.advance(0.1)
	check(sample["extra"]<=0.10001,"bounded extrapolation")
	for i in range(5,25):
		b.push(i,{1:{}},i*67)
	check(b.frames.size()==Buffer.CAPACITY,"bounded history")
	b.remove(1)
	check(b.frames[-1]["states"].is_empty(),"disconnected player removed")
	check(Discovery.parse(PackedByteArray()).is_empty(),"empty datagram")
	check(Discovery.parse("x".repeat(513).to_utf8_buffer()).is_empty(),"oversize datagram")
	var host = Discovery.new()
	var client = Discovery.new()
	var now := Time.get_ticks_msec()
	check(host.advertise(26740,26759),"UDP discovery listener")
	check(client.scan(now,"127.0.0.1",26759),"UDP search")
	var deadline := now+3000
	while client.rooms.is_empty() and Time.get_ticks_msec()<deadline:
		now = Time.get_ticks_msec()
		client.poll(now)
		host.poll(now,"Test host",2,false)
		await create_timer(0.02).timeout
	check(client.rooms.size()==1,"real UDP discovery roundtrip")
	if not client.rooms.is_empty():
		var entry: Dictionary = client.rooms.values()[0]
		check(entry["port"]==26740 and entry["players"]==2 and entry["address"]=="127.0.0.1","validated source endpoint")
	client.poll(Time.get_ticks_msec()+7000)
	check(client.rooms.is_empty(),"expired listing")
	client.close()
	host.close()
	var server := Room.new()
	server.name="Host"
	root.add_child(server)
	var guest := Room.new()
	guest.name="Guest"
	root.add_child(guest)
	if not server.host(26760,"Host") or not guest.join("127.0.0.1",26760,"Guest"):
		quit(1)
		return
	deadline = Time.get_ticks_msec()+5000
	while guest.rtt_ms<0 and Time.get_ticks_msec()<deadline:
		await create_timer(0.02).timeout
	check(guest.state=="Joined" and guest.rtt_ms>=0,"real ENet ping/pong")
	guest.close_room()
	check(guest.rtt_ms<0,"metrics reset")
	server.close_room()
	print("Network quality failures: ",failures)
	quit(0 if failures==0 else 1)
