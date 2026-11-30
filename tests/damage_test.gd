extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Damage = preload("res://scripts/simulation/damage_state.gd")
const Challenge = preload("res://scripts/simulation/challenge.gd")
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func run_test() -> void:
	var state = Damage.new()
	state.register_part(1, "armor")
	state.register_part(2, "block")
	state.hit(1, 40.0)
	state.hit(2, 40.0)
	check(state.ratio(1) > state.ratio(2), "armor resistance")
	var model = Blueprint.new()
	model.starter()
	model.add(Vector3i(0,2,0), "cargo")
	model.add(Vector3i(0,0,-2), "coupler", 2)
	model.add(Vector3i(0,0,-3), "trailer_hitch")
	model.add(Vector3i(0,0,-5), "platform")
	model.add(Vector3i(-2,0,-5), "wheel_free")
	model.add(Vector3i(2,0,-5), "wheel_free")
	model.add(Vector3i(0,1,-5), "cargo")
	var original: Dictionary = model.encode()
	var assembly := Assembly.new()
	root.add_child(assembly)
	if not assembly.setup(model, Vector3(0,3,0)):
		check(false, "setup")
		quit(1)
		return
	check(assembly.toggle_hitch() and assembly.joints.is_empty(), "manual decouple")
	check(assembly.toggle_hitch() and assembly.joints.size() == 1, "reconnect aligned hitch")
	var body := assembly.driver
	var motor: int = model.parts[Vector3i(0,1,-1)]["id"]
	var wheel: int = model.parts[Vector3i(-2,0,-1)]["id"]
	var mass := body.mass
	assembly.hit_part(body, motor, 20.0)
	check(float(body.get_meta("drive_power")) < 650.0, "partial motor damage")
	assembly.hit_part(body, motor, 10000.0)
	check(float(body.get_meta("drive_power")) == 0.0 and body.mass < mass, "destroyed motor removed")
	assembly.hit_part(body, wheel, 10000.0)
	check(not body.get_meta("runtime_parts").has(wheel), "wheel removed")
	var coupler: int = model.parts[Vector3i(0,0,-2)]["id"]
	assembly.hit_part(body, coupler, 10000.0)
	check(assembly.joints.is_empty() and not assembly.toggle_hitch(), "broken hitch cannot reconnect")
	var cargo_id: int = model.parts[Vector3i(0,2,0)]["id"]
	assembly.hit_part(body, cargo_id, 10000.0)
	check(is_equal_approx(assembly.damage.cargo_ratio(), 0.5), "cargo integrity tracks loss")
	check(model.encode() == original, "blueprint unchanged")
	check(assembly.debris.size() >= 4, "physical fragments spawned")
	var trailer: VehicleBody3D = assembly.cargo_bodies()[0]
	var trailer_cargo: int = model.parts[Vector3i(0,1,-5)]["id"]
	assembly.hit_part(trailer, trailer_cargo, 10000.0)
	var mode := Challenge.new()
	root.add_child(mode)
	mode.setup("cargo")
	mode.tick(0.1, body, false, assembly.cargo_bodies(), assembly.damage.cargo_ratio())
	check(mode.failed, "cargo loss fails delivery")
	print("Damage failures: ", failures)
	quit(0 if failures == 0 else 1)
