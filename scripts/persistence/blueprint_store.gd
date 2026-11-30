extends RefCounted

const PATH = "user://blueprint.json"
const MAX_BYTES = 65536

static func save_blueprint(blueprint: RefCounted) -> bool:
	var file := FileAccess.open(PATH + ".tmp", FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(JSON.stringify(blueprint.encode(), "\t"))
	file.flush()
	var result := file.get_error()
	file.close()
	if result != OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(PATH + ".tmp"), ProjectSettings.globalize_path(PATH)) == OK

static func load_blueprint(blueprint: RefCounted) -> bool:
	var file := FileAccess.open(PATH, FileAccess.READ)
	if file == null or file.get_length() > MAX_BYTES:
		return false
	var json := JSON.new()
	if json.parse(file.get_as_text()) != OK:
		return false
	return blueprint.decode(json.data)
