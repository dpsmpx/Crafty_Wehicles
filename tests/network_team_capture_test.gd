extends SceneTree
const Room=preload("res://scripts/network/room.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Capture=preload("res://scripts/network/capture_points.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func until(condition:Callable,seconds:float=7.0)->bool:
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
	if not host.host(26776,"Host"):
		quit(1)
		return
	var guests: Array[Node]=[]
	for i in range(3):
		var guest:=Room.new()
		guest.name="Guest"+str(i)
		root.add_child(guest)
		guests.append(guest)
		if not guest.join("127.0.0.1",26776,"Guest"+str(i)) or not await until(func():return guest.state=="Joined"):
			quit(1)
			return
	var model=Blueprint.new()
	model.starter()
	model.add(Vector3i(0,1,1),"pulse")
	host.publish(model)
	for guest in guests:
		guest.publish(model)
	if not await until(func():
		for entry in host.players.values():
			if entry["revision"]!=1:
				return false
		for guest in guests:
			if guest.players.size()!=4:
				return false
			for entry in guest.players.values():
				if entry["revision"]!=1:
					return false
		return true
	):
		quit(1)
		return
	check(host.start_drive("teams"),"four-player team session")
	if not await until(func():return is_instance_valid(guests[2].drive) and is_instance_valid(guests[2].drive.battle)):
		quit(1)
		return
	var battle:Node3D=host.drive.battle
	var friend:=0
	var enemies:Array[int]=[]
	for id in battle.entries:
		if id!=1 and battle.entries[id]["team"]==battle.entries[1]["team"]:
			friend=id
		elif id!=1:
			enemies.append(id)
	check(friend!=0 and enemies.size()==2,"balanced teams")
	check(not battle.opponents_for(1,host.drive.cars).has(host.drive.cars[friend]),"friendly exclusion")
	check(battle.opponents_for(1,host.drive.cars).size()==2,"two opponents")
	check(await until(func():return battle.countdown==0),"team countdown")
	for id in host.drive.cars:
		var body:VehicleBody3D=host.drive.body_for(id)
		body.freeze=true
		body.global_position=Vector3(30+float(host.drive.cars.keys().find(id))*12,3,40)
	host.drive.body_for(1).global_position=Vector3(0,3,0)
	host.drive.body_for(friend).global_position=Vector3(0,3,8)
	for i in range(4):
		await physics_frame
	var hp:float=host.drive.cars[friend].damage.total_ratio()
	var shots:int=battle.weapons.shots
	for i in range(20):
		host.submit_input(0,0,true,0.016,true)
		await physics_frame
	host.submit_input(0,0,true,0.016,false)
	check(battle.weapons.shots>shots and is_equal_approx(host.drive.cars[friend].damage.total_ratio(),hp),"physical friendly shot causes no damage")
	var cab:int=model.parts[Vector3i(0,1,0)]["id"]
	for id in enemies:
		var car:Node3D=host.drive.cars[id]
		car.hit_part(car.driver,cab,10000.0)
	check(await until(func():return guests[2].drive.battle.ended),"team result replicated")
	check(battle.winning_team==battle.entries[1]["team"],"winning team")
	host.stop_drive()
	check(await until(func():return not is_instance_valid(guests[2].drive)),"team cleanup")
	check(host.start_drive("capture"),"capture starts")
	if not await until(func():return is_instance_valid(guests[2].drive) and is_instance_valid(guests[2].drive.battle.capture)):
		quit(1)
		return
	battle=host.drive.battle
	var capture:Node3D=battle.capture
	check(await until(func():return battle.countdown==0),"capture countdown")
	for id in host.drive.cars:
		var body:VehicleBody3D=host.drive.body_for(id)
		body.freeze=true
		body.global_position=Vector3(30+float(host.drive.cars.keys().find(id))*12,2,40)
	host.drive.body_for(1).global_position=Capture.LOCATIONS[0]+Vector3.UP*1.6
	host.drive.body_for(enemies[0]).global_position=Capture.LOCATIONS[0]+Vector3(2,1.6,0)
	check(await until(func():return capture.zones[0]["contested"]),"contested")
	check(capture.zones[0]["owner"]==0 and capture.zones[0]["progress"]==0,"contested cannot capture")
	host.drive.body_for(enemies[0]).global_position=Vector3(45,2,40)
	check(await until(func():return capture.zones[0]["owner"]==battle.entries[1]["team"]),"uncontested capture")
	check(await until(func():return guests[2].drive.battle.capture.zones[0]["owner"]==battle.entries[1]["team"]),"owner replicated")
	check(await until(func():return capture.scores[0]>0),"capture scores")
	host.drive.body_for(1).global_position=Vector3(30,2,40)
	host.drive.body_for(enemies[0]).global_position=Capture.LOCATIONS[0]+Vector3.UP*1.6
	check(await until(func():return capture.zones[0]["owner"]==2),"enemy can retake")
	check(not capture.validate({"scores":[-1,0],"zones":capture.zones}),"invalid scores")
	# Controlled host fixture puts the team just below the target, then lets scoring finish normally.
	capture.scores[1]=Capture.GOAL-1
	check(await until(func():return guests[2].drive.battle.ended),"score victory delivered")
	check(battle.winning_team==2 and guests[2].drive.battle.winning_team==2,"same capture winner")
	host.stop_drive()
	check(await until(func():return not is_instance_valid(guests[2].drive)),"capture cleanup")
	for guest in guests:
		guest.close_room()
	host.close_room()
	print("Team/capture failures: ",failures)
	quit(0 if failures==0 else 1)
