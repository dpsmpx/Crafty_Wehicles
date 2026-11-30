extends RefCounted

const PATH = "user://blueprint.json"
const MAX_BYTES = 65536

static func slot_path(slot: int) -> String:
	return PATH if slot == 0 else "user://blueprint_%d.json" % slot

static func save_blueprint(blueprint, slot: int = 0) -> bool:
	if slot < 0 or slot > 2:
		return false
	var path := slot_path(slot)
	var file := FileAccess.open(path + ".tmp", FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(JSON.stringify(blueprint.encode(), "\t"))
	file.flush()
	var result := file.get_error()
	file.close()
	if result != OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(path + ".tmp"), ProjectSettings.globalize_path(path)) == OK

static func load_blueprint(blueprint, slot: int = 0) -> bool:
	if slot < 0 or slot > 2:
		return false
	var file := FileAccess.open(slot_path(slot), FileAccess.READ)
	if file == null or file.get_length() > MAX_BYTES:
		return false
	var json := JSON.new()
	if json.parse(file.get_as_text()) != OK:
		return false
	return blueprint.decode(json.data)
