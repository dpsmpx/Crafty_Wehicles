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
var gate_hold := 0.0

func setup(track: String, show_markers: bool = true) -> void:
	id = track
	spec = Tracks.TRACKS[id]
	if not show_markers:
		return
	for i in range(spec["points"].size()):
		var gate := Node3D.new()
		gate.position = spec["points"][i]+Vector3.UP*float(Tracks.gate(id,i).get("marker_y",0.0))
		var rule: Dictionary=Tracks.gate(id,i)
		var radius: float=rule.get("radius",spec["radius"])
		var plate := Visuals.box(Vector3(radius*1.6,0.04,radius*1.6),Color(0.24,0.74,0.46) if i == 0 else Color(0.31,0.42,0.57))
		plate.position.y = 0.07
		gate.add_child(plate)
		if rule.has("heading"):
			var heading: Vector3=rule["heading"]
			gate.rotation.y=atan2(heading.x,heading.z)
			# A physical-world direction cue, independent of the billboard label.
			var arrow_color:=Color(0.96,0.91,0.44)
			var stem:=Visuals.box(Vector3(0.24,0.03,1.6),arrow_color)
			stem.position=Vector3(0,0.11,0)
			gate.add_child(stem)
			for side in [-1,1]:
				var tip:=Visuals.box(Vector3(0.20,0.03,0.9),arrow_color)
				tip.position=Vector3(side*0.28,0.11,0.65)
				tip.rotation.y=-side*PI/4.0
				gate.add_child(tip)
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

# Heading is the horizontal vehicle +Z axis; upright is the full body +Y axis.
# A vertical forward axis cannot satisfy a heading constraint.
static func orientation_ok(basis: Basis, rule: Dictionary) -> bool:
	if rule.has("upright_deg"):
		var up:=basis.y.normalized()
		if up.dot(Vector3.UP)<cos(deg_to_rad(float(rule["upright_deg"]))):
			return false
	if rule.has("heading"):
		var forward:=basis.z
		forward.y=0.0
		if forward.length_squared()<0.0001:
			return false
		var heading: Vector3=rule["heading"]
		if forward.normalized().dot(heading.normalized())<cos(deg_to_rad(float(rule.get("heading_deg",20.0)))):
			return false
	return true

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
	var rule: Dictionary=Tracks.gate(id,index)
	var distance := point.distance_to(goal)
	var actual_distance:=distance
	if previous_valid and previous.distance_to(point) <= 12.0 and previous.distance_squared_to(point) > 0.00001:
		distance = minf(distance,Geometry3D.get_closest_point_to_segment(goal,previous,point).distance_to(goal))
	previous = point
	previous_valid = true
	var radius: float=rule.get("radius",spec["radius"])
	var minimum: float=rule.get("min_y",-10.0)
	var maximum: float=rule.get("max_y",5.0)
	var hold: float=rule.get("hold",0.0)
	if body.global_position.y>maximum or body.global_position.y<minimum or distance>radius or (rule.has("min_y") and actual_distance>radius):
		gate_hold=0.0
		return
	if (rule.has("heading") or rule.has("upright_deg")) and (actual_distance>radius or not orientation_ok(body.global_basis,rule)):
		gate_hold=0.0
		return
	if hold>0:
		# Stationary checks use actual position, never a swept segment.
		if actual_distance>radius or body.linear_velocity.length()>float(rule.get("max_speed",0.8)):
			gate_hold=0.0
			return
		gate_hold+=delta
		if gate_hold+0.00001<hold:
			return
	gate_hold=0.0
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
	if not finished and not failed and index<spec["points"].size():
		var rule: Dictionary=Tracks.gate(id,index)
		if rule.has("hold"):
			suffix+=" | "+Locale.text("Stop %.1f / %.1f s",language)%[gate_hold,rule["hold"]]
		if rule.has("min_y"):
			suffix+=" | "+Locale.text("Elevated checkpoint",language)
		if rule.has("heading"):
			suffix+=" | "+Locale.text("Align with arrow (±%d°)",language)%int(rule.get("heading_deg",20.0))
		if rule.has("upright_deg"):
			suffix+=" | "+Locale.text("Keep upright (max %d°)",language)%int(rule["upright_deg"])
	return Locale.text("%s %d/%d | %.1f s",language) % [Locale.text(spec["name"],language),index,spec["points"].size(),elapsed] + suffix
