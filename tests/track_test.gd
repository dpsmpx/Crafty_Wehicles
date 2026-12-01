extends SceneTree
const Tracks = preload("res://scripts/domain/tracks.gd")
const Results = preload("res://scripts/persistence/results.gd")
const TrackWorld = preload("res://scripts/simulation/track_world.gd")
const Run = preload("res://scripts/simulation/track_run.gd")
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
	var vehicle := VehicleBody3D.new()
	world.add_child(vehicle)
	vehicle.freeze = true
	for id in Tracks.TRACKS:
		var map := Node3D.new()
		world.add_child(map)
		TrackWorld.create(map,id)
		check(map.get_child_count() > 5,"map geometry")
		map.queue_free()
		var run := Run.new()
		world.add_child(run)
		run.setup(id)
		vehicle.position = Vector3(0,1,0)
		run.tick(1.0,vehicle,1.0,false)
		check(not run.started and run.elapsed == 0.0,"timer waits for departure")
		vehicle.position = run.spec["points"][-1] + Vector3.UP
		run.tick(0.1,vehicle,1.0,false)
		check(run.index == 0,"cannot skip checkpoints")
		for i in range(run.spec["points"].size()):
			var point: Vector3=run.spec["points"][i]
			var rule: Dictionary=Tracks.gate(id,i)
			vehicle.position = point + Vector3.UP*(float(rule["min_y"])+0.3 if rule.has("min_y") else 1.0)
			vehicle.rotation=Vector3.ZERO
			if rule.has("heading"):
				var heading: Vector3=rule["heading"]
				vehicle.rotation.y=atan2(heading.x,heading.z)
			run.tick(maxf(1.0,float(rule.get("hold",0.0))),vehicle,0.9,false)
		check(run.finished and run.stars == 3,"finish ordered track "+id+" index="+str(run.index))
		var time: float = run.elapsed
		run.tick(10,vehicle,1.0,false)
		check(run.elapsed == time,"finish time immutable "+id)
		run.queue_free()
	var trial := Run.new()
	world.add_child(trial)
	trial.setup("quarry")
	trial.tick(0.1,vehicle,0.3,false)
	check(trial.failed,"trial integrity failure")
	var race := Run.new()
	world.add_child(race)
	race.setup("sprint")
	vehicle.position = Vector3(0,1,2)
	race.tick(121.0,vehicle,1.0,false)
	check(race.failed,"time limit")
	var store = Results.new()
	check(store.submit("circuit",40,0.8),"record silver")
	check(store.submit("circuit",25,0.9),"record gold")
	check(store.submit("circuit",50,1.0),"slower completion")
	check(store.records["circuit"]["best"] == 25.0 and store.records["circuit"]["stars"] == 3 and store.records["circuit"]["count"] == 3,"best not overwritten")
	check(not store.submit("quarry",20,0.1) and not store.submit("invalid",10,1),"invalid result")
	var path := "user://test_track_results.cfg"
	check(store.save_results(path),"save")
	var restored = Results.new()
	restored.load_results(path)
	check(restored.records == store.records and restored.total_stars() == 3,"persistent result")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("Track failures: ",failures)
	quit(0 if failures == 0 else 1)
