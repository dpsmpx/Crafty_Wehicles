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
func until(condition:Callable,seconds:float=6.0)->bool:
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
	if not host.host(26772,"Host") or not client.join("127.0.0.1",26772,"Guest"):
		quit(1)
		return
	if not await until(func():return client.state=="Joined"):
		quit(1)
		return
	var host_results: Array=[]
	var client_results: Array=[]
	host.mission_completed.connect(func(mode,result):host_results.append([mode,result]))
	client.mission_completed.connect(func(mode,result):client_results.append([mode,result]))
	var model=Blueprint.new()
	model.starter()
	model.add(Vector3i(0,1,1),"pulse")
	host.publish(model)
	client.publish(model)
	var id:=client.local_id()
	if not await until(func():return host.players[id]["revision"]==1 and client.players[1]["revision"]==1):
		quit(1)
		return
	check(not host.start_drive("teams"),"four players required for teams")
	check(host.start_drive("pvp"),"PvP starts")
	if not await until(func():return is_instance_valid(client.drive) and is_instance_valid(client.drive.battle)):
		quit(1)
		return
	var battle:Node3D=host.drive.battle
	check(await until(func():return battle.countdown==0 and client.drive.battle.countdown==0),"shared countdown")
	var shooter:Node3D=host.drive.cars[id]
	var target:Node3D=host.drive.cars[1]
	shooter.driver.freeze=true
	target.driver.freeze=true
	shooter.driver.global_position=Vector3(0,3,0)
	target.driver.global_position=Vector3(0,3,8)
	for i in range(4):
		await physics_frame
	check(client.submit_action("weapon_group"),"remote group request")
	check(await until(func():return client.drive.battle.entries[id]["group"]==1),"group selection synchronized")
	check(client.drive.battle.entries[id]["group_ammo"]==8,"group ammo synchronized")
	var hp:float=target.damage.total_ratio()
	for i in range(30):
		client.submit_input(0,0,true,1.0/60.0,true)
		await physics_frame
	check(battle.weapons.shots>0 and battle.weapons.hits>0 and target.damage.total_ratio()<hp,"remote fire hits host physical target")
	check(await until(func():return client.drive.battle.entries[id]["ammo"]<8),"ammo synchronized")
	check(client.drive.battle.entries[id]["group"]==1 and client.drive.battle.entries[id]["group_ammo"]<8,"selected group ammo replicated")
	check(await until(func():return client.drive.battle.last_shot_tick>=0),"shot traces received")
	client.submit_input(0,0,true,0.1,false)
	check(client.submit_action("reload"),"reload request")
	check(await until(func():return client.drive.battle.entries[id]["ammo"]==8 and client.drive.battle.entries[id]["reserve"]<40),"reload synchronized")
	var cab:int=model.parts[Vector3i(0,1,0)]["id"]
	target.hit_part(target.driver,cab,10000.0)
	check(await until(func():return client.drive.battle.ended),"terminal result")
	check(battle.winner==id and client.drive.battle.winner==id,"same winner")
	check(host_results.size()==1 and client_results.size()==1,"both peers recorded match")
	host.emit_mission_result()
	client.emit_mission_result()
	check(host_results.size()==1 and client_results.size()==1,"no duplicate match results")
	if host_results.size()==1 and client_results.size()==1:
		check(host_results[0][1]["outcome"]=="loss" and client_results[0][1]["outcome"]=="win","personal outcomes")
	var shots:int=battle.weapons.shots
	for i in range(15):
		client.submit_input(0,0,true,0.05,true)
		await physics_frame
	check(battle.weapons.shots==shots,"no fire after match")
	host.stop_drive()
	check(await until(func():return not is_instance_valid(client.drive)),"cleanup")
	client.close_room()
	host.close_room()
	print("Network battle failures: ",failures)
	quit(0 if failures==0 else 1)
