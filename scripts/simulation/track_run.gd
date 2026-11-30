extends Node3D
const Tracks = preload("res://scripts/domain/tracks.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Locale = preload("res://scripts/ui/locale.gd")
var id := "circuit"
var language := "en"
var spec: Dictionary = {}
var index := 0
var elapsed := 0.0
var integrity := 1.0
var finished := false
var failed := false
var stars := 0
var started := false
var markers: Array[Node3D] = []
var previous := Vector3.ZERO
var previous_valid := false
var result_saved := false

func setup(track: String, show_markers: bool = true) -> void:
	id = track
	spec = Tracks.TRACKS[id]
	if not show_markers:
		return
	for i in range(spec["points"].size()):
		var gate := Node3D.new()
		gate.position = spec["points"][i]
		var plate := Visuals.box(Vector3(5.5,0.04,5.5),Color(0.24,0.74,0.46) if i == 0 else Color(0.31,0.42,0.57))
		plate.position.y = 0.07
		gate.add_child(plate)
		for x in [-3.0,3.0]:
			var pole := Visuals.box(Vector3(0.22,2.8,0.22),Color(0.92,0.76,0.28))
			pole.position = Vector3(x,1.4,0)
			gate.add_child(pole)
		var label := Label3D.new()
		label.text = str(i+1)
		label.position.y = 3.2
		label.font_size = 64
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		gate.add_child(label)
		add_child(gate)
		markers.append(gate)

func tick(delta: float, body: VehicleBody3D, condition: float, disabled: bool) -> void:
	if finished or failed:
		return
	integrity = clampf(condition,0.0,1.0)
	if disabled or body.global_position.y < -10 or (spec["mode"] == "trial" and integrity < 0.45):
		failed = true
		return
	var point := body.global_position
	point.y = 0
	if not started:
		if Vector2(point.x,point.z).length() < 1.0 and body.linear_velocity.length() < 0.5:
			return
		started = true
	elapsed += delta
	if elapsed > float(spec["limit"]):
		failed = true
		return
	var goal: Vector3 = spec["points"][index]
	var distance := point.distance_to(goal)
	if previous_valid and previous.distance_to(point) <= 12.0 and previous.distance_squared_to(point) > 0.00001:
		distance = minf(distance,Geometry3D.get_closest_point_to_segment(goal,previous,point).distance_to(goal))
	previous = point
	previous_valid = true
	if body.global_position.y > 5.0 or distance > float(spec["radius"]):
		return
	# Exactly one ordered checkpoint per tick.
	if not markers.is_empty():
		var plate: MeshInstance3D = markers[index].get_child(0)
		plate.material_override = Visuals.material(Color(0.19,0.34,0.25))
	index += 1
	if index == spec["points"].size():
		stars = Tracks.medal(id,maxf(elapsed,0.001),integrity)
		finished = stars > 0
		failed = not finished
	elif not markers.is_empty():
		var plate: MeshInstance3D = markers[index].get_child(0)
		plate.material_override = Visuals.material(Color(0.24,0.74,0.46))

func summary() -> String:
	var suffix := ""
	if finished:
		suffix = " | " + Locale.text("Finished",language) + " " + "★".repeat(stars)
	elif failed:
		suffix = " | " + Locale.text("Failed",language)
	elif not started:
		suffix = " | " + Locale.text("Ready",language)
	return Locale.text("%s %d/%d | %.1f s",language) % [Locale.text(spec["name"],language),index,spec["points"].size(),elapsed] + suffix
