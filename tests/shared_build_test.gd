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
	if not host.host(26764,"Host") or not client.join("127.0.0.1",26764,"Guest"):
		quit(1)
		return
	if not await until(func(): return client.state=="Joined"):
		quit(1)
		return
	var model = Blueprint.new()
	model.starter()
	var original: Dictionary = model.encode()
	check(host.start_build(model),"host starts shared build")
	if not await until(func(): return client.building()):
		quit(1)
		return
	check(not host.start_drive(),"exclusive build and drive")
	var op := {"type":"place","cell":[1,1,1],"kind":"block","yaw":0,"mirror":true}
	check(client.submit_build(op),"client requests mirror placement")
	check(await until(func(): return client.build_revision==2 and not client.build_waiting),"accepted edit acknowledged")
	check(host.shared_build.model.parts.size()==17 and client.build_payload==host.build_payload,"same mirrored design")
	await create_timer(0.12).timeout
	check(client.submit_build({"type":"place","cell":[0,1,1],"kind":"block","yaw":0},1),"stale proposal sent")
	check(await until(func(): return not client.build_waiting),"conflict acknowledged")
	check(client.build_revision==2 and not client.build_message.is_empty(),"stale rejected")
	await create_timer(0.12).timeout
	client.submit_build({"type":"undo"})
	check(await until(func(): return not client.build_waiting),"nonhost undo rejected")
	check(host.build_revision==2,"no unauthorized undo")
	check(host.submit_build({"type":"undo"}),"host undo")
	check(await until(func(): return client.build_revision==3),"undo replicated")
	check(host.shared_build.model.parts.size()==15,"global undo")
	await create_timer(0.12).timeout
	check(host.submit_build({"type":"redo"}),"host redo")
	check(await until(func(): return client.build_revision==4),"redo replicated")
	var id: int = host.shared_build.model.parts[Vector3i(1,1,1)]["id"]
	await create_timer(0.12).timeout
	client.submit_build({"type":"remove","cell":[1,1,1],"part":id,"mirror":true})
	check(await until(func(): return client.build_revision==5 and not client.build_waiting),"client removes mirrored parts")
	check(host.shared_build.model.parts.size()==15,"removed pair")
	check(model.encode()==original,"original local model unchanged")
	var late := Room.new()
	late.name="Late"
	root.add_child(late)
	check(late.join("127.0.0.1",26764,"Late"),"late join")
	check(await until(func(): return late.building() and late.build_revision==5),"late join gets current design")
	host.stop_build()
	check(await until(func(): return not client.building() and not late.building()),"stop replicated")
	client.close_room()
	late.close_room()
	host.close_room()
	print("Shared build failures: ",failures)
	quit(0 if failures==0 else 1)
