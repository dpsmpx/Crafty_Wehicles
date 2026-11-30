extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const TrackRun = preload("res://scripts/simulation/track_run.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")
const Locale = preload("res://scripts/ui/locale.gd")
var player: Node3D
var player_run: Node3D
var participants: Array[Dictionary] = []
var countdown := 3.0
var language := "en"
var place := 1
var finished := false
var failed := false
var finish_order: Array[int] = []
var elapsed := 0.0
const LIMIT_RECOVERY := 1.5

func setup(owner: Node3D, track: String) -> void:
	player = owner
	player_run = TrackRun.new()
	player_run.language = language
	add_child(player_run)
	player_run.setup(track)
	participants.append({"id":0,"assembly":player,"run":player_run})
	for i in range(2):
		var design = Blueprint.new()
		design.starter()
		var opponent := Assembly.new()
		add_child(opponent)
		var spawn := Vector3(-5.5 if i==0 else 5.5,1.6,-2.0)
		if not opponent.setup(design,spawn):
			opponent.queue_free()
			continue
		var run := TrackRun.new()
		add_child(run)
		run.setup(track,false)
		var flag := Label3D.new()
		flag.text = "AI %d" % (i+1)
		flag.position = Vector3(0,2.2,0)
		flag.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		flag.font_size = 48
		flag.modulate = Color(0.8,0.9,1.0) if i==0 else Color(1.0,0.8,0.5)
		opponent.driver.add_child(flag)
		participants.append({"id":i+1,"assembly":opponent,"run":run,"stalled":0.0,"reverse":0.0,"speed_limit":8.0 if i==0 else 10.0})
	# All competitors use the same countdown, never a per-car clock.
	for item in participants:
		item["assembly"].driver.freeze = true

func waiting() -> bool:
	return countdown > 0.0

func progress(item: Dictionary) -> float:
	var run: Node3D = item["run"]
	if run.failed:
		return -1.0
	if run.finished:
		return 1000.0
	var points: Array = run.spec["points"]
	var origin: Vector3 = Vector3.ZERO if run.index == 0 else points[run.index-1]
	var destination: Vector3 = points[run.index]
	var body: VehicleBody3D = item["assembly"].driver
	var position := body.global_position
	position.y = 0.0
	var segment := destination-origin
	var fraction := clampf((position-origin).dot(segment)/maxf(segment.length_squared(),0.01),0.0,0.999)
	return float(run.index)+fraction

func ranking() -> Array[int]:
	var ordered: Array = participants.duplicate()
	ordered.sort_custom(func(a,b):
		var ai := finish_order.find(a["id"])
		var bi := finish_order.find(b["id"])
		if ai >= 0 or bi >= 0:
			return ai >= 0 and (bi < 0 or ai < bi)
		var pa := progress(a)
		var pb := progress(b)
		return a["id"] < b["id"] if is_equal_approx(pa,pb) else pa > pb
	)
	var ids: Array[int] = []
	for item in ordered:
		ids.append(item["id"])
	return ids

func steer_ai(item: Dictionary, delta: float) -> void:
	var car: Node3D = item["assembly"]
	var run: Node3D = item["run"]
	var body: VehicleBody3D = car.driver
	if run.finished or run.failed:
		car.apply_input(0,0,true,delta)
		return
	var goal: Vector3 = run.spec["points"][run.index]
	var offset := body.to_local(goal)
	var heading := atan2(offset.x,offset.z)
	var speed := body.linear_velocity.length()
	var distance := Vector2(offset.x,offset.z).length()
	if speed < 0.55:
		item["stalled"] += delta
	else:
		item["stalled"] = 0.0
	if item["stalled"] > LIMIT_RECOVERY:
		item["reverse"] = 0.85
		item["stalled"] = 0.0
	if item["reverse"] > 0.0:
		item["reverse"] -= delta
		car.apply_input(-0.65,clampf(heading,-1.0,1.0),false,delta)
		return
	var steer := clampf(-heading*1.6,-1.0,1.0)
	var desired := float(item["speed_limit"]) * lerpf(1.0,0.40,clampf(absf(heading)/1.4,0,1))
	if distance < 5.0:
		desired = minf(desired,5.0)
	var brake := speed > desired + 1.5
	var throttle := clampf((desired-speed)*0.35,0.18,1.0)
	car.apply_input(throttle,steer,brake,delta)

func tick(delta: float) -> void:
	if finished or failed:
		return
	if countdown > 0:
		countdown = maxf(0.0,countdown-delta)
		if countdown <= 0:
			for item in participants:
				item["assembly"].driver.freeze = false
				item["run"].started = true
		return
	elapsed += delta
	for item in participants:
		var car: Node3D = item["assembly"]
		var run: Node3D = item["run"]
		if item["id"] != 0:
			car.step_damage(delta)
			steer_ai(item,delta)
		run.tick(delta,car.driver,car.damage.total_ratio(),car.combat_disabled())
		if run.finished and not finish_order.has(item["id"]):
			finish_order.append(item["id"])
	place = ranking().find(0)+1
	finished = player_run.finished
	failed = player_run.failed
	if finished or failed:
		for item in participants:
			item["assembly"].apply_input(0,0,true,delta)

func summary() -> String:
	if waiting():
		return Locale.text("Start in %d",language) % ceili(countdown)
	return player_run.summary()+" | "+Locale.text("Place %d/%d",language) % [place,participants.size()]
