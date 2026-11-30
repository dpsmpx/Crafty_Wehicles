extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Race = preload("res://scripts/simulation/race.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Results = preload("res://scripts/persistence/results.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	var world := Node3D.new()
	root.add_child(world)
	Ground.solid(world,Vector3(0,-0.5,20),Vector3(100,1,100),Color.WHITE)
	var model = Blueprint.new()
	model.starter()
	var player := Assembly.new()
	world.add_child(player)
	if not player.setup(model,Vector3(0,1.6,0)):
		quit(1)
		return
	var race := Race.new()
	world.add_child(race)
	race.setup(player,"circuit")
	check(race.participants.size()==3,"three physical competitors")
	race.tick(1.0)
	check(race.waiting() and player.driver.freeze and race.elapsed==0,"shared countdown")
	race.tick(2.0)
	check(not race.waiting() and not player.driver.freeze and race.player_run.started,"synchronized start")
	var ai: Node3D = race.participants[1]["assembly"]
	var start: Vector3 = ai.driver.global_position
	for i in range(100):
		race.tick(1.0/60.0)
		await physics_frame
	check(ai.driver.global_position.distance_to(start)>0.5,"physical AI movement")
	check(race.participants[1]["run"].elapsed>0,"AI progress runtime")
	var ai_run: Node3D = race.participants[1]["run"]
	ai_run.index = 3
	race.player_run.index = 1
	check(race.ranking().find(1)<race.ranking().find(0),"checkpoint order ranks cars")
	ai_run.finished = true
	race.finish_order.append(1)
	race.player_run.index = 7
	player.driver.global_position = Vector3(0,1,0)
	race.tick(0.1)
	check(race.finished and race.place == 2,"finishing order")
	var store = Results.new()
	check(store.submit_mission("race_circuit",30,1,2),"race result")
	check(store.records["race_circuit"]["stars"]==2,"second place silver")
	check(store.submit_mission("arena",45,0.9),"battle result")
	check(store.submit_mission("convoy",100,0.7),"cargo result")
	check(not store.submit_mission("race_sprint",30,1,4),"invalid race position")
	check(not store.submit_mission("convoy",400,1),"mission deadline")
	check(store.total_stars()==7,"mission medals count")
	var path := "user://test_mission_results.cfg"
	check(store.save_results(path),"save mission records")
	var loaded = Results.new()
	loaded.load_results(path)
	check(loaded.records==store.records,"mission records loaded")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("Race and mission failures: ",failures)
	quit(0 if failures==0 else 1)
