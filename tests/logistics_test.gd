extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Logistics = preload("res://scripts/simulation/logistics.gd")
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
	model.add(Vector3i(0,1,1), "gripper")
	model.add(Vector3i(1,1,1), "winch")
	model.add(Vector3i(-1,1,1), "battery")
	model.add(Vector3i(-1,1,0), "wire")
	model.add(Vector3i(-1,1,-1), "wire")
	var original: Dictionary = model.encode()
	var assembly := Assembly.new()
	root.add_child(assembly)
	if not assembly.setup(model, Vector3(0,3,0)):
		quit(1)
		return
	assembly.driver.freeze = true
	var mission := Logistics.new()
	root.add_child(mission)
	mission.setup(assembly)
	mission.crate.gravity_scale = 0
	mission.crate.global_position = Vector3(0,4,2.8)
	for i in range(3):
		await physics_frame
	var battery: int = model.parts[Vector3i(-1,1,1)]["id"]
	mission.toggle()
	assembly.step_energy(0,1.0/60.0)
	check(is_instance_valid(mission.joint) and not mission.active.is_empty(), "physical gripper attached")
	check(assembly.energy.charge[battery] < 120.0, "attachment consumes energy")
	mission.toggle()
	assembly.step_energy(0,1.0/60.0)
	check(mission.active.is_empty() and mission.joint == null, "release")
	mission.select_next()
	mission.crate.global_position = Vector3(1,4,6)
	mission.crate.linear_velocity = Vector3.ZERO
	for i in range(3):
		await physics_frame
	mission.toggle()
	assembly.step_energy(0,1.0/60.0)
	check(not mission.active.is_empty() and is_instance_valid(mission.cable), "winch attaches")
	var start: float = mission.length
	var distance: float = mission.crate.global_position.distance_to(mission.anchor(mission.active))
	mission.adjust_length(-1)
	mission.adjust_length(-1)
	for i in range(90):
		assembly.step_energy(0,1.0/60.0)
		await physics_frame
	check(mission.length < start - 0.3, "winch reels in")
	check(mission.crate.global_position.distance_to(mission.anchor(mission.active)) < distance - 0.1, "physical cargo pulled")
	assembly.hit_part(assembly.driver, mission.active["id"], 10000.0)
	assembly.step_energy(0,1.0/60.0)
	check(mission.active.is_empty(), "destroyed equipment releases cargo")
	mission.crate.freeze = true
	mission.crate.linear_velocity = Vector3.ZERO
	for i in range(mission.checkpoints.size()):
		mission.crate.global_position = mission.checkpoints[i] + Vector3.UP * 0.6
		mission.tick(0.5)
		if i == mission.checkpoints.size() - 1:
			check(not mission.finished, "requires stationary unload time")
			mission.tick(0.6)
	check(mission.finished and mission.index == 3, "unloaded cargo delivered")
	check(model.encode() == original, "blueprint unchanged")
	print("Logistics failures: ", failures)
	quit(0 if failures == 0 else 1)
