extends Node3D
const Sounds = preload("res://scripts/audio/sounds.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const MAX_EVENTS := 10
const MAX_VEHICLES := 3
var master := 0.8
var motors := 0.65
var effects := 0.8
var muted := false
var voices: Array[Dictionary] = []
var loops: Dictionary = {}
var last_events: Dictionary = {}
var clock := 0.0
var accepted := 0
var dropped := 0
var running := true

func _ready() -> void:
	add_to_group("crafty_audio")
	for i in range(MAX_EVENTS):
		var player := AudioStreamPlayer3D.new()
		player.max_distance = 55.0
		player.unit_size = 8.0
		add_child(player)
		voices.append({"player":player,"until":0.0})
	# Warm the compact sound cache before the first shot or impact.
	for key in ["engine","electric","road","gravel","mud","ice","actuator","shot","impact","break","attach","release","reload","checkpoint","finish","fail"]:
		Sounds.get_sound(key)

func configure(settings) -> void:
	master = settings.master_volume
	motors = settings.engine_volume
	effects = settings.effects_volume
	muted = settings.audio_muted
	if muted or master <= 0:
		stop_all()

func gain(value: float) -> float:
	return linear_to_db(maxf(0.0001,clampf(value,0.0,1.0)))

static func emit_at(source: Node, kind: String, point: Vector3, strength: float = 1.0) -> void:
	if source.is_inside_tree():
		var audio := source.get_tree().get_first_node_in_group("crafty_audio")
		if is_instance_valid(audio):
			audio.event(kind,point,strength)

func event(kind: String, point: Vector3, strength: float = 1.0) -> bool:
	if muted or not running or master <= 0 or effects <= 0:
		return false
	var listener := get_viewport().get_camera_3d()
	if is_instance_valid(listener) and listener.global_position.distance_to(point)>60.0:
		return false
	var key := kind+":"+str(Vector3i((point/3.0).floor()))
	if clock-float(last_events.get(key,-10.0))<0.07:
		dropped += 1
		return false
	for voice in voices:
		if float(voice["until"])>clock:
			continue
		var player: AudioStreamPlayer3D = voice["player"]
		player.stop()
		player.stream = Sounds.get_sound(kind)
		player.global_position = point
		player.volume_db = gain(master*effects*clampf(strength,0.1,1.0)*0.65)
		player.pitch_scale = clampf(0.9+strength*0.15,0.8,1.15)
		player.play()
		voice["until"] = clock + player.stream.get_length()/player.pitch_scale
		last_events[key] = clock
		accepted += 1
		return true
	dropped += 1
	return false

func loop_player(body: VehicleBody3D, kind: String) -> AudioStreamPlayer3D:
	var player := AudioStreamPlayer3D.new()
	player.stream = Sounds.get_sound(kind)
	player.unit_size = 8.0
	player.max_distance = 48.0
	body.add_child(player)
	player.volume_db = -80.0
	return player

func register_vehicle(assembly) -> void:
	if not is_instance_valid(assembly) or not is_instance_valid(assembly.driver) or loops.size()>=MAX_VEHICLES:
		return
	var body: VehicleBody3D = assembly.driver
	var id := body.get_instance_id()
	if loops.has(id):
		return
	loops[id] = {"assembly":assembly,"body":body,"engine":loop_player(body,"engine"),"road":loop_player(body,"road"),"mechanism":loop_player(body,"actuator"),"engine_kind":"engine","road_kind":"road"}

func set_loop(player: AudioStreamPlayer3D, level: float, pitch: float) -> void:
	var new_pitch:=clampf(pitch,0.5,2.5)
	var new_gain:=gain(level)
	if not is_equal_approx(player.pitch_scale,new_pitch):
		player.pitch_scale=new_pitch
	if not is_equal_approx(player.volume_db,new_gain):
		player.volume_db=new_gain
	if level>0.005:
		if not player.playing:
			player.play()
	elif player.playing:
		player.stop()

func update(delta: float) -> void:
	clock += delta
	if last_events.size()>128:
		for key in last_events.keys():
			if clock-float(last_events[key])>0.2:
				last_events.erase(key)
		if last_events.size()>128:
			last_events.clear()
	for id in loops.keys():
		var entry: Dictionary = loops[id]
		if not is_instance_valid(entry["body"]) or not is_instance_valid(entry["assembly"]):
			loops.erase(id)
			continue
		var body: VehicleBody3D = entry["body"]
		var car: Node3D = entry["assembly"]
		var speed := body.linear_velocity.length()
		var throttle := absf(float(car.effective_throttle))
		var power := float(body.get_meta("drive_power",0.0))
		var electric := false
		var combustion := false
		for part in body.get_meta("runtime_index",{}).get("motors",[]):
			var spec: Dictionary=Catalog.TYPES[part["kind"]]
			electric=electric or (spec.has("power") and spec.get("electric",false))
			combustion=combustion or (spec.has("power") and not spec.get("electric",false))
		var engine_kind := "electric" if electric and not combustion else "engine"
		var surface: String = body.get_meta("surface","")
		var road_kind := surface if surface in ["gravel","mud","ice"] else "road"
		for pair in [["engine",engine_kind],["road",road_kind]]:
			var category: String = pair[0]
			var kind: String = pair[1]
			if entry[category+"_kind"]!=kind:
				entry[category].stop()
				entry[category].stream = Sounds.get_sound(kind)
				entry[category+"_kind"] = kind
		var scale := master if running and not muted else 0.0
		var engine_level := scale*motors*(0.12+throttle*0.30+minf(speed/30.0,0.18)) if power>0 and not body.freeze else 0.0
		set_loop(entry["engine"],engine_level,0.65+minf(speed/20.0,1.0)+throttle*0.5)
		var road_level := scale*effects*minf(speed/20.0,0.5) if int(body.get_meta("surface_contacts",0))>0 and not body.freeze else 0.0
		set_loop(entry["road"],road_level,0.7+minf(speed/22.0,1.2))
		var moving := 0.0
		for link in car.actuators():
			if not link["broken"]:
				moving = maxf(moving,float(link["powered"]))
		set_loop(entry["mechanism"],scale*effects*moving*0.35,1.0)

func stop_all() -> void:
	for voice in voices:
		voice["player"].stop()
		voice["until"] = 0.0
	for entry in loops.values():
		for key in ["engine","road","mechanism"]:
			if is_instance_valid(entry[key]):
				entry[key].stop()
	last_events.clear()

func reset_vehicles() -> void:
	stop_all()
	for entry in loops.values():
		for key in ["engine","road","mechanism"]:
			if is_instance_valid(entry[key]):
				entry[key].queue_free()
	loops.clear()
