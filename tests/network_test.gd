extends SceneTree
const Room = preload("res://scripts/network/room.gd")
const Protocol = preload("res://scripts/network/protocol.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func until(condition: Callable, seconds: float = 4.0) -> bool:
	var deadline := Time.get_ticks_msec()+roundi(seconds*1000)
	while Time.get_ticks_msec()<deadline:
		if condition.call():
			return true
		await create_timer(0.02).timeout
	return condition.call()
func run_test() -> void:
	var model = Blueprint.new()
	model.starter()
	check(not Protocol.decode_blueprint(JSON.stringify(model.encode())).is_empty(),"validated blueprint")
	check(Protocol.decode_blueprint("x".repeat(Protocol.MAX_BLUEPRINT_BYTES+1)).is_empty(),"payload limit")
	var invalid: Dictionary = model.encode()
	invalid["parts"][0]["kind"] = "unknown"
	check(Protocol.decode_blueprint(JSON.stringify(invalid)).is_empty(),"invalid part rejected")
	check(not Protocol.valid_address("https://example.com") and Protocol.valid_address("127.0.0.1"),"numeric IP validation")
	var host := Room.new()
	host.name = "Host"
	root.add_child(host)
	var client := Room.new()
	client.name = "Client"
	root.add_child(client)
	var port := 26740
	var started := false
	for candidate in range(26740,26745):
		if host.host(candidate,"Host"):
			port = candidate
			started = true
			break
	check(started,"ENet server")
	if not started:
		quit(1)
		return
	check(client.join("127.0.0.1",port,"Guest"),"ENet client")
	var joined: bool = await until(func(): return client.state=="Joined" and host.players.size()==2)
	check(joined,"real loopback handshake")
	if not joined:
		quit(1)
		return
	var id := client.local_id()
	check(client.publish(model),"client submits blueprint")
	var synced: bool = await until(func(): return host.players[id]["revision"]==1 and client.players[id]["revision"]==1)
	check(synced and host.shared_design(id)==model.encode(),"host validated and distributed blueprint")
	check(not host.accept_design(id,0,JSON.stringify(model.encode())),"stale revision rejected")
	check(host.publish(model),"host publishes")
	check(await until(func(): return client.players[1]["revision"]==1),"host blueprint replicated")
	var copy: Dictionary = client.shared_design(1)
	copy["parts"].clear()
	check(client.shared_design(1)["parts"].size()==15,"copy isolated")
	client.close_room()
	check(await until(func(): return host.players.size()==1),"disconnect removes roster")
	check(client.players.is_empty() and client.state=="Offline","client cleanup")
	host.close_room()
	check(host.players.is_empty(),"host cleanup")
	print("Network failures: ",failures)
	quit(0 if failures==0 else 1)
