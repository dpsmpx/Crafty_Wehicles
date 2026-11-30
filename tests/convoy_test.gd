extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Convoy = preload("res://scripts/simulation/convoy.gd")
var failures := 0
func check(ok: bool, description: String) -> void:
	if not ok:
		push_error(description)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	var model = Blueprint.new()
	model.starter()
	model.add(Vector3i(0,0,2),"platform")
	model.add(Vector3i(0,0,-2),"coupler",2)
	model.add(Vector3i(0,0,-3),"trailer_hitch")
	model.add(Vector3i(0,0,-5),"platform")
	model.add(Vector3i(-2,0,-5),"wheel_free")
	model.add(Vector3i(2,0,-5),"wheel_free")
	check(model.drive_error().is_empty(),"tractor and trailer decks")
	var original: Dictionary = model.encode()
	var world := Node3D.new()
	root.add_child(world)
	var terrain := Node3D.new()
	world.add_child(terrain)
	Convoy.create_world(terrain)
	check(terrain.get_child_count() >= 12,"obstacle route")
	var assembly := Assembly.new()
	world.add_child(assembly)
	if not assembly.setup(model,Vector3(0,3,0)):
		quit(1)
		return
	for body in assembly.bodies:
		body.freeze = true
	var mission := Convoy.new()
	world.add_child(mission)
	mission.setup(assembly)
	check(mission.loads.size() == 2,"two independent cargo bodies")
	var a: Node3D = mission.loads[0]
	var b: Node3D = mission.loads[1]
	check(a.crate.mass == 80 and b.crate.mass == 125,"different physical weights")
	a.crate.gravity_scale = 0
	b.crate.gravity_scale = 0
	a.request_secure()
	b.request_secure()
	assembly.step_energy(0,1.0/60.0)
	check(not a.active.is_empty() and not b.active.is_empty(),"simultaneous securing")
	if a.active.is_empty() or b.active.is_empty():
		quit(1)
		return
	check(a.active["body"] != b.active["body"],"tractor and trailer attachments")
	check(is_instance_valid(a.joint) and is_instance_valid(b.joint),"two independent joints")
	check(not mission.tool_free(a.active,b),"occupied deck cannot be reused")
	# A physical joint carries its independent cargo with the moving deck.
	var deck: VehicleBody3D = a.active["body"]
	var start: Vector3 = a.crate.global_position
	deck.global_position += Vector3(0,0,1)
	for i in range(30):
		await physics_frame
	check(a.crate.global_position.distance_to(start) > 0.2,"secured cargo follows deck")
	a.release()
	check(b.active.size()>0,"release only selected cargo")
	assembly.hit_part(b.active["body"],b.active["id"],10000.0)
	assembly.step_energy(0,1.0/60.0)
	check(b.active.is_empty(),"destroyed deck releases its cargo")
	for load in mission.loads:
		load.crate.freeze = true
		load.crate.linear_velocity = Vector3.ZERO
	for i in range(a.checkpoints.size()):
		a.crate.global_position = a.checkpoints[i]+Vector3.UP*0.6
		mission.tick(1.1)
	check(a.finished and not mission.finished,"one delivered cargo not sufficient")
	a.crate.global_position += Vector3(9,0,0)
	mission.tick(0.1)
	check(not a.finished,"moved delivered cargo must be returned")
	a.crate.global_position = a.checkpoints[-1]+Vector3.UP*0.6
	for i in range(b.checkpoints.size()):
		b.crate.global_position = b.checkpoints[i]+Vector3.UP*0.6
		mission.tick(1.1)
	check(mission.finished and not mission.failed,"both unloaded cargo delivered")
	check(model.encode()==original,"immutable blueprint")
	print("Convoy failures: ",failures)
	quit(0 if failures==0 else 1)
