extends SceneTree
const Tutorial = preload("res://scripts/domain/tutorial.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	var tutorial = Tutorial.new()
	var model = Blueprint.new()
	for i in range(Tutorial.LESSONS.size()):
		check(tutorial.prepare(model,i),"lesson prepares")
		check(not tutorial.build_ready(model),"incomplete build")
		var data: Dictionary = Tutorial.LESSONS[i]
		if i==4:
			model.configure_logic(data["cell"],{"a":1,"out":2,"threshold":0.1})
		else:
			check(model.add(data["cell"],data["kind"]),"missing part fits")
		check(tutorial.build_ready(model),"valid completed build "+str(i))
		var car := Assembly.new()
		root.add_child(car)
		check(car.setup(model,Vector3(0,3,0)),"lesson assembly "+str(i))
		car.queue_free()
		await process_frame
	var session = load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	var original: Dictionary = session.model.encode()
	var original_history = session.history
	var career: bool = session.settings.career
	session.begin_lesson(0)
	check(session.tutorial.active() and session.model.encode()!=original,"isolated exercise")
	session.start_test()
	check(not session.driving,"incomplete exercise cannot start")
	session.place()
	check(session.tutorial.build_ready(session.model),"UI placement")
	session.start_test()
	await physics_frame
	check(session.driving and is_instance_valid(session.assembly),"UI lesson starts")
	if not session.driving:
		quit(1)
		return
	var before: int = session.career_results.total_stars()
	session.record_mission("arena",1,1)
	check(session.career_results.total_stars()==before,"no reward from tutorial")
	session.exit_lesson()
	check(session.model.encode()==original and session.history==original_history and session.settings.career==career,"restores original design and history")
	tutorial.prepare(model,0)
	check(tutorial.finish() and not tutorial.finish(),"completion once")
	var path := "user://test_tutorial.cfg"
	check(tutorial.save_progress(path),"save progress")
	var loaded = Tutorial.new()
	loaded.load_progress(path)
	check(loaded.completed.has("build") and loaded.completed.size()==1,"load progress")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("Tutorial failures: ",failures)
	quit(0 if failures==0 else 1)
