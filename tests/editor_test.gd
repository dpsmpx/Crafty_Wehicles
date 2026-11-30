extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const History = preload("res://scripts/domain/edit_history.gd")
const Commands = preload("res://scripts/domain/build_commands.gd")
const Store = preload("res://scripts/persistence/blueprint_store.gd")
var failures := 0

func check(condition: bool, message: String) -> void:
	if not condition:
		push_error(message)
		failures += 1

func _initialize() -> void:
	var model = Blueprint.new()
	var history = History.new()
	var before: Dictionary = model.encode()
	var cell := Vector3i(2, 0, 1)
	check(Commands.place(model, cell, "block", 1, true), "mirror place")
	check(model.parts.size() == 2 and model.parts[Vector3i(-2, 0, 1)]["yaw"] == 3, "mirrored orientation")
	check(history.record(before, model.encode()), "record")
	check(not Commands.place(model, cell, "block", 1, true), "reject overlap atomically")
	check(model.parts.size() == 2, "no partial placement")
	check(history.undo(model) and model.parts.is_empty(), "undo pair")
	check(history.redo(model) and model.parts.size() == 2, "redo pair")
	before = model.encode()
	check(Commands.rotate(model, cell, true), "rotate pair")
	check(model.parts[cell]["yaw"] == 2 and model.parts[Vector3i(-2,0,1)]["yaw"] == 2, "paired rotation")
	history.record(before, model.encode())
	check(history.undo(model), "undo rotation")
	before = model.encode()
	check(Commands.place(model, Vector3i.ZERO, "cab", 0, true), "center plane single")
	history.record(before, model.encode())
	check(not history.redo(model), "new edit discards redo")
	check(model.parts.size() == 3, "center not duplicated")
	check(Store.save_blueprint(model, 2), "save slot 3")
	var copy = Blueprint.new()
	check(Store.load_blueprint(copy, 2) and copy.parts.size() == 3, "load slot 3")
	check(not Store.save_blueprint(model, -1), "reject invalid slot")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Store.slot_path(2)))
	check(Commands.remove(model, cell, true) and model.parts.size() == 1, "remove pair")
	print("Editor failures: ", failures)
	quit(0 if failures == 0 else 1)
