extends SceneTree
const Sounds = preload("res://scripts/audio/sounds.gd")
const Audio = preload("res://scripts/audio/game_audio.gd")
const Settings = preload("res://scripts/persistence/settings.gd")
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
	var engine := Sounds.get_sound("engine")
	check(engine.data.size()>1000 and engine.loop_mode==AudioStreamWAV.LOOP_FORWARD,"engine PCM loop")
	check(engine==Sounds.get_sound("engine"),"cached resource")
	check(Sounds.get_sound("shot").loop_mode==AudioStreamWAV.LOOP_DISABLED,"one-shot")
	check(engine.data!=Sounds.get_sound("electric").data,"distinct engine sounds")
	var audio := Audio.new()
	root.add_child(audio)
	var settings = Settings.new()
	settings.master_volume = 0.35
	settings.engine_volume = 0.6
	settings.effects_volume = 0.75
	var path := "user://test_audio_settings.cfg"
	check(settings.save_settings(path),"save sound settings")
	var restored = Settings.new()
	restored.load_settings(path)
	check(is_equal_approx(restored.master_volume,0.35) and is_equal_approx(restored.engine_volume,0.6) and is_equal_approx(restored.effects_volume,0.75),"restore volumes")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	audio.configure(restored)
	for i in range(Audio.MAX_EVENTS):
		check(audio.event("shot",Vector3(i*4,0,0)),"allocated bounded voice")
	check(not audio.event("impact",Vector3.ZERO),"voice budget")
	check(audio.accepted==Audio.MAX_EVENTS and audio.dropped==1,"pool counts")
	audio.update(1.0)
	check(audio.event("impact",Vector3.ZERO),"voice reusable")
	check(not audio.event("impact",Vector3.ZERO),"rate limit")
	var model = Blueprint.new()
	model.starter()
	var car := Assembly.new()
	root.add_child(car)
	if not car.setup(model,Vector3(0,3,0)):
		quit(1)
		return
	audio.register_vehicle(car)
	audio.register_vehicle(car)
	check(audio.loops.size()==1,"unique vehicle audio")
	car.apply_input(1,0,false)
	audio.update(0.1)
	var entry: Dictionary = audio.loops[car.driver.get_instance_id()]
	check(entry["engine"].volume_db > -80.0,"dynamic engine level")
	restored.audio_muted = true
	audio.configure(restored)
	check(not audio.event("shot",Vector3.ZERO),"mute suppresses events")
	audio.update(0.1)
	check(not entry["engine"].playing,"mute stops loops")
	audio.reset_vehicles()
	check(audio.loops.is_empty(),"reset clears sources")
	print("Audio failures: ",failures)
	quit(0 if failures==0 else 1)
