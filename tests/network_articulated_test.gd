extends SceneTree
const Room = preload("res://scripts/network/room.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func until(condition: Callable, seconds: float=5.0) -> bool:
	var deadline := Time.get_ticks_msec()+roundi(seconds*1000)
	while Time.get_ticks_msec()<deadline:
		if condition.call():
			return true
		await create_timer(0.02).timeout
	return condition.call()
func run_test() -> void:
	var host := Room.new()
	host.name="Host"
	root.add_child(host)
	var client := Room.new()
	client.name="Client"
	root.add_child(client)
	if not host.host(26749,"Host") or not client.join("127.0.0.1",26749,"Guest"):
		quit(1)
		return
	if not await until(func(): return client.state=="Joined"):
		quit(1)
		return
	var truck = Blueprint.new()
	truck.starter()
	truck.add(Vector3i(0,0,-2),"coupler",2)
	truck.add(Vector3i(0,0,-3),"trailer_hitch")
	truck.add(Vector3i(0,0,-5),"platform")
	truck.add(Vector3i(-2,0,-5),"wheel_free")
	truck.add(Vector3i(2,0,-5),"wheel_free")
	var lift = Blueprint.new()
	lift.starter()
	lift.add(Vector3i(0,1,1),"piston",Orientation.turn(0,Vector3.RIGHT,-1))
	lift.add(Vector3i(0,2,1),"actuator_head",Orientation.turn(0,Vector3.RIGHT,1))
	lift.add(Vector3i(0,3,1),"block")
	lift.add(Vector3i(-1,1,1),"battery")
	host.publish(truck)
	client.publish(lift)
	var id := client.local_id()
	if not await until(func(): return host.players[id]["revision"]==1 and client.players[1]["revision"]==1):
		quit(1)
		return
	check(host.start_drive(),"articulated designs admitted")
	if not await until(func(): return is_instance_valid(client.drive) and client.drive.last_tick>=1):
		quit(1)
		return
	check(host.drive.cars[1].bodies.size()==2 and client.drive.replica_groups[1].size()==2,"trailer group")
	check(host.drive.cars[id].bodies.size()==2 and client.drive.replica_groups[id].size()==2,"actuator group")
	check(client.drive.wheel_targets[1].size()==6,"six wheel transforms")
	var car: Node3D = host.drive.cars[id]
	car.driver.freeze = true
	var link: Dictionary = car.actuators()[0]
	link["b"].gravity_scale = 0
	client.submit_action("up")
	await create_timer(0.2).timeout
	client.submit_action("up")
	check(await until(func(): return float(link["target"])>=0.5),"remote actuator command")
	check(await until(func(): return absf(float(link["position"]))>0.07),"physical mechanism moves")
	check(await until(func(): return absf(float(client.drive.link_states[id][0]["position"]))>0.07),"mechanism telemetry replicated")
	check(host.submit_action("hitch"),"manual hitch release")
	check(await until(func(): return client.drive.link_states[1][0]["broken"]),"link break replicated")
	var trailer: Node3D = host.drive.cars[1]
	var wheel: int = truck.parts[Vector3i(2,0,-5)]["id"]
	trailer.hit_part(trailer.bodies[1],wheel,10000)
	check(await until(func(): return not client.drive.visuals[1][wheel].visible and client.drive.debris_nodes[1].has(wheel)),"trailer destruction and debris replicated")
	var before: int = client.drive.last_tick
	check(not client.drive.receive_snapshot(before+1,[{"id":1,"groups":[]}]),"malformed snapshot rejected")
	check(client.drive.last_tick==before,"atomic invalid snapshot")
	check(not host.drive.action(id,"unknown",Time.get_ticks_msec()),"invalid action rejected")
	host.stop_drive()
	check(await until(func(): return not is_instance_valid(client.drive)),"cleanup")
	client.close_room()
	host.close_room()
	print("Network articulated failures: ",failures)
	quit(0 if failures==0 else 1)
