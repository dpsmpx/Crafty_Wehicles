extends SceneTree
const Settings = preload("res://scripts/persistence/settings.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const Group = preload("res://scripts/domain/group_clipboard.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Store = preload("res://scripts/persistence/blueprint_store.gd")
var failures := 0

func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures += 1

func _initialize() -> void:
	var settings = Settings.new()
	var path := "user://test_settings.cfg"
	settings.locale = "ru"
	settings.favorite_parts.assign(["block","servo"])
	settings.fps = 30
	settings.physics_hz=60
	settings.shadows = false
	settings.graphics_profile="auto"
	settings.performance_hud=true
	settings.show_fps=true
	settings.slot = 2
	settings.sensitivity = 1.5
	settings.button_size = 1.2
	settings.touch_layout="mirrored"
	settings.touch_margin=40
	settings.gamepad_enabled=false
	settings.gamepad_invert_steer=true
	settings.gamepad_dead_zone=0.25
	settings.gamepad_trigger_dead_zone=0.12
	check(settings.save_settings(path), "save settings")
	var restored = Settings.new()
	restored.load_settings(path)
	check(restored.favorite_parts==["block","servo"],"favorites roundtrip")
	check(restored.touch_layout=="mirrored" and restored.touch_margin==40,"touch layout roundtrip")
	check(not restored.gamepad_enabled and restored.gamepad_invert_steer and is_equal_approx(restored.gamepad_dead_zone,0.25) and is_equal_approx(restored.gamepad_trigger_dead_zone,0.12),"gamepad settings roundtrip")
	var cfg:=ConfigFile.new()
	cfg.set_value("controls","gamepad_enabled","invalid")
	cfg.set_value("controls","gamepad_dead_zone",5.0)
	cfg.set_value("controls","gamepad_trigger_dead_zone",-1.0)
	check(cfg.save(path)==OK,"write malformed settings")
	var bounded=Settings.new()
	bounded.load_settings(path)
	check(bounded.gamepad_enabled and is_equal_approx(bounded.gamepad_dead_zone,0.40) and is_equal_approx(bounded.gamepad_trigger_dead_zone,0.05),"invalid setting types and bounded ranges")
	check(restored.physics_hz==60,"physics preference roundtrip")
	check(bounded.physics_hz==120,"missing physics setting defaults to 120")
	check(restored.graphics_profile=="auto" and restored.performance_hud and restored.show_fps,"graphics settings roundtrip")
	check(restored.locale == "ru" and restored.fps == 30 and not restored.shadows and restored.slot == 2 and is_equal_approx(restored.sensitivity, 1.5) and is_equal_approx(restored.button_size, 1.2), "settings roundtrip")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	check(Locale.text("Battle", "ru") == "Бой" and Locale.text("Battle", "en") == "Battle", "locale fallback")
	var model = Blueprint.new()
	model.add(Vector3i.ZERO, "block")
	model.add(Vector3i(1,0,0), "motor", 2)
	var clipboard = Group.new()
	check(clipboard.copy_box(model, Vector3i(1,0,0), Vector3i.ZERO) == 2, "group selection")
	check(not clipboard.paste(model, Vector3i.ZERO) and model.parts.size() == 2, "atomic overlap reject")
	check(clipboard.paste(model, Vector3i(3,0,0)) and model.parts.size() == 4, "paste")
	check(model.parts[Vector3i(4,0,0)]["yaw"] == 2, "preserve orientation")
	check(model.parts[Vector3i(4,0,0)]["id"] != model.parts[Vector3i(1,0,0)]["id"], "new IDs")
	check(not clipboard.paste(model, Vector3i(16,0,0)), "reject boundary")
	var exchange := "user://test_exchange.json"
	check(Store.export_blueprint(model, exchange), "export")
	var copy = Blueprint.new()
	check(Store.import_blueprint(copy, exchange) and copy.parts.size() == 4, "import")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(exchange))
	print("Settings/group failures: ", failures)
	quit(0 if failures == 0 else 1)
