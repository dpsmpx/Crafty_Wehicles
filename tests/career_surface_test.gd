extends SceneTree
const Career = preload("res://scripts/domain/career.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Results = preload("res://scripts/persistence/results.gd")
const Surface = preload("res://scripts/simulation/surface.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Settings = preload("res://scripts/persistence/settings.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	check(Career.TIERS.size() == Catalog.TYPES.size(),"all parts assigned")
	check(Career.unlocked_count(0) == 7 and Career.unlocked_count(7) == Catalog.TYPES.size(),"progression")
	check(Career.available("logic_input",0,false) and not Career.available("logic_input",0,true),"creative unlimited")
	var model = Blueprint.new()
	model.starter()
	check(Career.locked_part(model,0,true).is_empty(),"starter eligible")
	model.add(Vector3i(0,1,1),"battery")
	check(Career.locked_part(model,0,true) == "battery" and Career.locked_part(model,3,true).is_empty(),"locked design")
	var creative = Results.new()
	var career = Results.new()
	creative.submit("circuit",20,1)
	check(career.total_stars() == 0,"creative records isolated")
	career.submit("circuit",50,1)
	check(career.total_stars() == 2 and Career.track_requirement("quarry") <= career.total_stars(),"career opens tracks")
	var settings = Settings.new()
	settings.career = true
	var path := "user://test_career.cfg"
	check(settings.save_settings(path),"career setting saved")
	var loaded = Settings.new()
	loaded.load_settings(path)
	check(loaded.career,"career preference restored")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	check(Surface.profile("mud")["grip"] < Surface.profile("asphalt")["grip"],"mud lower grip")
	check(Surface.profile("mud")["drag"] > Surface.profile("asphalt")["drag"],"mud higher drag")
	var world := Node3D.new()
	root.add_child(world)
	Ground.solid(world,Vector3(0,-0.5,0),Vector3(50,1,50),Color.WHITE,0,"mud")
	model.starter()
	var car := Factory.create(model)
	car.position = Vector3(0,1.6,0)
	world.add_child(car)
	for i in range(100):
		await physics_frame
		Surface.update(car)
	check(car.get_meta("surface_contacts",0) > 0 and car.get_meta("surface","") == "mud","actual wheel contact surface")
	for entry in car.get_meta("runtime_parts").values():
		var wheel: VehicleWheel3D = entry["wheel"]
		if is_instance_valid(wheel) and wheel.is_in_contact():
			check(is_equal_approx(wheel.wheel_friction_slip,0.95),"actual wheel grip updated")
	print("Career/surface failures: ",failures)
	quit(0 if failures == 0 else 1)
