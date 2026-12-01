extends RefCounted

const Browser=preload("res://scripts/domain/catalog_browser.gd")
var favorite_parts: Array[String]=[]
const PATH := "user://settings.cfg"
var locale := "en"
var fps := 120
var physics_hz := 120
var shadows := true
var graphics_profile := "high"
var performance_hud := false
var show_fps := false
var slot := 0
var sensitivity := 1.0
var button_size := 1.0
var touch_layout := "split"
var touch_margin := 16.0
var gamepad_enabled := true
var gamepad_invert_steer := false
var gamepad_dead_zone := 0.16
var gamepad_trigger_dead_zone := 0.10
var career := false
var master_volume := 0.8
var engine_volume := 0.65
var effects_volume := 0.8
var audio_muted := false

func load_settings(path: String = PATH) -> void:
	var cfg := ConfigFile.new()
	if cfg.load(path) != OK:
		return
	favorite_parts=Browser.normalize_favorites(cfg.get_value("ui","favorite_parts",[]))
	var career_value: Variant = cfg.get_value("ui","career",false)
	if career_value is bool:
		career = career_value
	for key in ["master_volume","engine_volume","effects_volume"]:
		var value: Variant = cfg.get_value("audio",key,get(key))
		if (value is float or value is int) and is_finite(float(value)):
			set(key,clampf(float(value),0.0,1.0))
	var mute: Variant = cfg.get_value("audio","muted",false)
	if mute is bool:
		audio_muted = mute
	var lang = cfg.get_value("ui", "locale", "en")
	if lang is String and lang in ["en", "ru"]:
		locale = lang
	var rate = cfg.get_value("graphics", "fps", 120)
	if rate is int and rate in [30,60,90,120]:
		fps = rate
	# Existing 60 FPS default would otherwise cap the new benchmark.
	if OS.has_feature("mobile") and cfg.get_value("graphics","fps_revision",0)!=1 and fps==60:
		fps=120
	var physics_rate: Variant=cfg.get_value("simulation","physics_hz",120)
	if physics_rate is int and physics_rate in [60,120]:
		physics_hz=physics_rate
	var profile: Variant=cfg.get_value("graphics","profile",graphics_profile)
	if profile is String and profile in ["low","balanced","high","auto"]:
		graphics_profile=profile
	var overlay: Variant=cfg.get_value("graphics","performance_hud",false)
	if overlay is bool:
		performance_hud=overlay
	var shadow_value = cfg.get_value("graphics", "shadows", shadows)
	if shadow_value is bool:
		shadows = shadow_value
	var fps_overlay: Variant=cfg.get_value("graphics","show_fps",false)
	if fps_overlay is bool:
		show_fps=fps_overlay
	# No automatic graphics downgrade. Existing explicitly saved settings remain.
	var slot_value = cfg.get_value("ui", "slot", 0)
	if slot_value is int and slot_value >= 0 and slot_value <= 2:
		slot = slot_value
	var sens = cfg.get_value("controls", "sensitivity", 1.0)
	if (sens is float or sens is int) and is_finite(float(sens)):
		sensitivity = clampf(float(sens), 0.5, 2.0)
	var layout: Variant=cfg.get_value("controls","touch_layout","split")
	if layout is String and layout in ["center","split","mirrored"]:
		touch_layout=layout
	var margin: Variant=cfg.get_value("controls","touch_margin",16.0)
	if (margin is float or margin is int) and is_finite(float(margin)):
		touch_margin=clampf(float(margin),8,48)
	for key in ["gamepad_enabled","gamepad_invert_steer"]:
		var value: Variant=cfg.get_value("controls",key,get(key))
		if value is bool:
			set(key,value)
	for key in ["gamepad_dead_zone","gamepad_trigger_dead_zone"]:
		var value: Variant=cfg.get_value("controls",key,get(key))
		if (value is int or value is float) and is_finite(float(value)):
			set(key,clampf(float(value),0.05,0.40))
	var size_value = cfg.get_value("controls", "button_size", 1.0)
	if (size_value is float or size_value is int) and is_finite(float(size_value)):
		button_size = clampf(float(size_value), 0.8, 1.2)

func save_settings(path: String = PATH) -> bool:
	var cfg := ConfigFile.new()
	for key in ["master_volume","engine_volume","effects_volume"]:
		cfg.set_value("audio",key,get(key))
	cfg.set_value("audio","muted",audio_muted)
	cfg.set_value("ui", "locale", locale)
	cfg.set_value("ui","career",career)
	cfg.set_value("ui","favorite_parts",Browser.normalize_favorites(favorite_parts))
	cfg.set_value("ui", "slot", slot)
	cfg.set_value("graphics", "fps", fps)
	cfg.set_value("graphics","fps_revision",1)
	cfg.set_value("simulation","physics_hz",physics_hz)
	cfg.set_value("graphics", "shadows", shadows)
	cfg.set_value("graphics","profile",graphics_profile)
	cfg.set_value("graphics","performance_hud",performance_hud)
	cfg.set_value("graphics","show_fps",show_fps)
	cfg.set_value("controls", "sensitivity", sensitivity)
	cfg.set_value("controls", "button_size", button_size)
	cfg.set_value("controls","touch_layout",touch_layout)
	cfg.set_value("controls","touch_margin",touch_margin)
	for key in ["gamepad_enabled","gamepad_invert_steer","gamepad_dead_zone","gamepad_trigger_dead_zone"]:
		cfg.set_value("controls",key,get(key))
	var temp := path + ".tmp"
	if cfg.save(temp) != OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(temp), ProjectSettings.globalize_path(path)) == OK
