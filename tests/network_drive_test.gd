extends SceneTree
const Room = preload("res://scripts/network/room.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures+=1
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
	if not host.host(26748,"Host") or not client.join("127.0.0.1",26748,"Guest"):
		quit(1)
		return
	if not await until(func(): return client.state=="Joined"):
		quit(1)
		return
	check(not host.start_drive(),"requires published designs")
	var model = Blueprint.new()
	model.starter()
	model.configure_transmission(Vector3i(0,1,0),{"mode":"manual","profile":"road"})
	host.publish(model)
	client.publish(model)
	var id := client.local_id()
	if not await until(func(): return host.players[id]["revision"]==1 and client.players[1]["revision"]==1):
		quit(1)
		return
	check(host.start_drive(),"host starts driving")
	if not await until(func(): return is_instance_valid(client.drive) and client.drive.last_tick>=1):
		quit(1)
		return
	check(client.submit_action("gear_up"),"remote shift request")
	check(await until(func():return client.drive.gears.get(id,0)==2),"remote gear replicated")
	await create_timer(0.35).timeout
	check(client.submit_action("gear_down"),"remote downshift")
	check(await until(func():return client.drive.gears.get(id,0)==1),"remote downshift replicated")
	check(host.drive.cars[1].transmission.gear==1,"only sender gearbox affected")
	check(host.drive.cars.size()==2 and client.drive.cars.size()==2,"two vehicles")
	check(host.drive.body_for(id) is VehicleBody3D and not client.drive.body_for(id) is VehicleBody3D,"authority only on host")
	var start: Vector3 = host.drive.body_for(id).position
	for i in range(150):
		client.submit_input(1,0,false,1.0/60.0)
		await physics_frame
	check(host.drive.body_for(id).position.distance_to(start)>0.5,"remote input moves real vehicle")
	check(client.drive.body_for(id).position.distance_to(host.drive.body_for(id).position)<4.0,"client follows authoritative vehicle")
	check(not host.drive.accept_input(id,-1,1,0,false,Time.get_ticks_msec()),"invalid input sequence")
	check(not host.drive.accept_input(id,999999,2,0,false,Time.get_ticks_msec()),"invalid throttle")
	var car: Node3D = host.drive.cars[id]
	var part: int = model.parts[Vector3i(2,0,-1)]["id"]
	car.hit_part(car.driver,part,10000)
	check(await until(func(): return not client.drive.visuals[id][part].visible),"part destruction synchronized")
	await create_timer(0.8).timeout
	check(car.driver.brake>0 and car.driver.engine_force==0,"input timeout brakes")
	host.stop_drive()
	check(await until(func(): return not is_instance_valid(client.drive)),"host stops session")
	check(host.state=="Hosting" and client.state=="Joined","room retained")
	client.close_room()
	host.close_room()
	print("Network driving failures: ",failures)
	quit(0 if failures==0 else 1)
