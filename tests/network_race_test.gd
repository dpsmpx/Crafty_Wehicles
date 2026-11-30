extends SceneTree
const Room=preload("res://scripts/network/room.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func until(condition:Callable,seconds:float=5.0)->bool:
	var deadline:=Time.get_ticks_msec()+roundi(seconds*1000)
	while Time.get_ticks_msec()<deadline:
		if condition.call():
			return true
		await create_timer(0.02).timeout
	return condition.call()
func run_test()->void:
	var host:=Room.new()
	host.name="Host"
	root.add_child(host)
	var client:=Room.new()
	client.name="Client"
	root.add_child(client)
	if not host.host(26768,"Host") or not client.join("127.0.0.1",26768,"Guest"):
		quit(1)
		return
	if not await until(func():return client.state=="Joined"):
		quit(1)
		return
	var model=Blueprint.new()
	model.starter()
	host.publish(model)
	client.publish(model)
	var id:=client.local_id()
	if not await until(func():return host.players[id]["revision"]==1 and client.players[1]["revision"]==1):
		quit(1)
		return
	check(host.start_drive("sprint"),"race starts")
	if not await until(func():return is_instance_valid(client.drive) and is_instance_valid(client.drive.race)):
		quit(1)
		return
	var race:Node3D=host.drive.race
	check(race.countdown>0 and host.drive.cars[id].driver.freeze,"common start lock")
	check(await until(func():return race.countdown==0 and client.drive.race.countdown==0,6),"start synchronized")
	var guest:VehicleBody3D=host.drive.cars[id].driver
	var own:VehicleBody3D=host.drive.cars[1].driver
	guest.freeze=true
	own.freeze=true
	guest.global_position=race.spec["points"][-1]+Vector3.UP
	await physics_frame
	await physics_frame
	check(race.entries[id]["index"]==0,"cannot skip gates")
	for point in race.spec["points"]:
		guest.global_position=point+Vector3.UP
		await physics_frame
		await physics_frame
	check(race.entries[id]["state"]=="finished" and race.entries[id]["place"]==1,"guest finishes first")
	for point in race.spec["points"]:
		own.global_position=point+Vector3.UP
		await physics_frame
		await physics_frame
	check(race.ended and race.entries[1]["place"]==2,"authoritative finishing order")
	check(await until(func():return client.drive.race.ended),"reliable final result")
	check(client.drive.race.entries==race.entries,"same standings")
	var revision:int=client.drive.race.received
	check(not client.drive.race.receive({"revision":revision+1,"ended":true,"elapsed":0,"countdown":0,"entries":{}}),"invalid result rejected")
	check(client.drive.race.received==revision,"invalid result atomic")
	host.stop_drive()
	check(await until(func():return not is_instance_valid(client.drive)),"race cleanup")
	client.close_room()
	host.close_room()
	print("Network race failures: ",failures)
	quit(0 if failures==0 else 1)
