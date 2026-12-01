extends SceneTree

var failures := 0

func check(condition: bool, description: String) -> void:
	if not condition:
		push_error(description)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func run_test() -> void:
	var session = load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	check(session.model.parts.size() == 15 and not session.driving, "editor opens with starter")
	session.start_test()
	await physics_frame
	await process_frame
	check(session.driving and is_instance_valid(session.vehicle), "enter test mode")
	if not is_instance_valid(session.vehicle):
		quit(1)
		return
	for i in range(Engine.physics_ticks_per_second):
		await physics_frame
	var start: Vector3 = session.vehicle.position
	session.held["gas"] = true
	for i in range(2*Engine.physics_ticks_per_second):
		await physics_frame
	session.held.clear()
	check(session.vehicle.position.distance_to(start) > 0.5, "vehicle moves under throttle")
	session.spawn_vehicle()
	await physics_frame
	check(is_instance_valid(session.vehicle), "reset vehicle")
	session.show_editor()
	await process_frame
	check(not session.driving and session.model.parts.size() == 15, "return preserves blueprint")
	check(not session.has_node("HUD/DriveControls"), "drive controls removed")
	print("Session test failures: ", failures)
	quit(0 if failures == 0 else 1)
