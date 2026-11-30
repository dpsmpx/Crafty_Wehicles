extends SceneTree

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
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
	model.remove(Vector3i(0,1,-1))
	model.add(Vector3i(0,1,-1), "electric_motor")
	model.add(Vector3i(-1,1,-1), "switch")
	model.add(Vector3i(-1,1,0), "battery")
	model.add(Vector3i(-1,1,1), "generator")
	model.add(Vector3i(0,1,1), "wire")
	model.add(Vector3i(1,1,1), "lamp")
	var original: Dictionary = model.encode()
	var assembly := Assembly.new()
	root.add_child(assembly)
	check(model.drive_error().is_empty(), "valid electric vehicle")
	if not assembly.setup(model, Vector3(0,3,0)):
		quit(1)
		return
	var id: int = model.parts[Vector3i(-1,1,0)]["id"]
	var motor: int = model.parts[Vector3i(0,1,-1)]["id"]
	var lamp: int = model.parts[Vector3i(1,1,1)]["id"]
	assembly.step_energy(1.0, 1.0)
	check(is_equal_approx(float(assembly.energy.charge[id]), 110.0), "generation and battery serve motor and lamp")
	check(is_equal_approx(float(assembly.driver.get_meta("drive_power")), 850.0), "full electric power")
	check(assembly.energy.powered[lamp] > 0.99, "lamp powered")
	assembly.energy.toggle_switches()
	assembly.step_energy(1.0, 1.0)
	check(is_zero_approx(float(assembly.driver.get_meta("drive_power"))), "open switch isolates motor")
	check(is_equal_approx(float(assembly.energy.charge[id]), 120.0), "surplus recharges storage")
	assembly.energy.toggle_switches()
	assembly.energy.charge[id] = 0.0
	assembly.step_energy(1.0, 1.0)
	check(is_equal_approx(float(assembly.driver.get_meta("drive_power")), 510.0), "generation-limited motor")
	assembly.hit_part(assembly.driver, model.parts[Vector3i(-1,1,-1)]["id"], 10000.0)
	assembly.step_energy(1.0, 1.0)
	check(is_zero_approx(float(assembly.driver.get_meta("drive_power"))), "destroyed conductor interrupts power")
	check(model.encode() == original, "design immutable")
	check(assembly.energy.powered.get(motor, -1.0) == 0.0, "motor power telemetry")
	print("Energy failures: ", failures)
	quit(0 if failures == 0 else 1)
