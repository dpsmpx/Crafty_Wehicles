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
	var guest:=Room.new()
	guest.name="Guest"
	root.add_child(guest)
	if not host.host(26780,"Host") or not guest.join("127.0.0.1",26780,"Guest"):
		quit(1)
		return
	if not await until(func():return guest.state=="Joined"):
		quit(1)
		return
	var outcomes: Array=[]
	host.mission_completed.connect(func(mode,result):outcomes.append([mode,result]))
	var model=Blueprint.new()
	model.starter()
	model.add(Vector3i(0,1,1),"gripper")
	model.add(Vector3i(1,1,1),"winch")
	model.add(Vector3i(-1,1,1),"battery")
	host.publish(model)
	guest.publish(model)
	var id:=guest.local_id()
	if not await until(func():return host.players[id]["revision"]==1 and guest.players[1]["revision"]==1):
		quit(1)
		return
	check(host.start_drive("coop_freight"),"co-op starts")
	if not await until(func():return is_instance_valid(guest.drive) and is_instance_valid(guest.drive.freight) and guest.drive.freight.received>=0):
		quit(1)
		return
	var freight:Node3D=host.drive.freight
	var a:Node3D=freight.loads[0]
	var b:Node3D=freight.loads[1]
	check(a.crate.mass==80 and b.crate.mass==125,"different masses")
	check(not guest.drive.freight.crate_nodes[0] is RigidBody3D,"client visual only")
	host.drive.body_for(1).freeze=true
	host.drive.body_for(id).freeze=true
	host.drive.body_for(1).global_position=Vector3(0,3,0)
	host.drive.body_for(id).global_position=Vector3(12,3,0)
	for load in freight.loads:
		load.crate.gravity_scale=0
		load.crate.linear_velocity=Vector3.ZERO
	a.crate.global_position=Vector3(0,4,2.8)
	b.crate.global_position=Vector3(12,4,2.8)
	for i in range(4):
		await physics_frame
	check(host.submit_action("attach"),"host attach")
	check(await until(func():return freight.owners[0]==1 and is_instance_valid(a.joint)),"physical host joint")
	check(not freight.action(id,"attach"),"cannot steal attached cargo")
	check(guest.submit_action("cargo"),"guest selects other crate")
	check(await until(func():return freight.selections[id]["cargo"]==1),"selection received")
	await create_timer(0.15).timeout
	check(guest.submit_action("attach"),"guest attaches")
	check(await until(func():return freight.owners[1]==id and is_instance_valid(b.joint)),"independent remote joint")
	check(await until(func():return guest.drive.freight.rows[0]["owner"]==1 and guest.drive.freight.rows[1]["owner"]==id),"both owners replicated")
	check(a.active["id"]==b.active["id"] and a.active["body"]!=b.active["body"],"per-car part identity")
	await create_timer(0.15).timeout
	host.submit_action("attach")
	check(await until(func():return freight.owners[0]==0),"host releases")
	guest.close_room()
	check(await until(func():return freight.owners[1]==0 and b.active.is_empty()),"disconnect releases remote cargo")
	# Controlled host fixture checks that the two physical loads must both finish.
	for load in freight.loads:
		load.crate.freeze=true
		load.crate.linear_velocity=Vector3.ZERO
	for point in a.checkpoints:
		a.crate.global_position=point+Vector3.UP*0.6
		freight.tick(1.1)
	check(a.finished and not freight.finished,"one load insufficient")
	for point in b.checkpoints:
		b.crate.global_position=point+Vector3.UP*0.6
		freight.tick(1.1)
	check(freight.finished and not freight.failed,"both loads delivered")
	check(await until(func():return outcomes.size()==1),"host completion recorded")
	host.emit_mission_result()
	check(outcomes.size()==1 and outcomes[0][0]=="coop_freight" and outcomes[0][1]["outcome"]=="win","one freight result")
	host.stop_drive()
	host.close_room()
	print("Network freight failures: ",failures)
	quit(0 if failures==0 else 1)
