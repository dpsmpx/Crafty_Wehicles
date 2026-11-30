extends RefCounted
const Store=preload("res://scripts/persistence/blueprint_store.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const PATH: String="user://editor_recovery.json"
var path: String=PATH
var last_saved: Dictionary={}
var pending:=false
var dirty:=false
var elapsed:=0.0

func inspect() -> bool:
	pending=FileAccess.file_exists(path)
	return pending

func changed() -> void:
	dirty=true

func tick(delta: float, model) -> bool:
	if pending or not dirty:
		return true
	elapsed+=delta
	if elapsed<5.0:
		return true
	elapsed=0.0
	return flush(model)

func flush(model) -> bool:
	if pending or not dirty:
		return true
	var payload: Dictionary=model.encode()
	if payload==last_saved:
		dirty=false
		return true
	if not Store.export_blueprint(model,path):
		return false
	last_saved=payload.duplicate(true)
	dirty=false
	return true

func restore(model) -> bool:
	if not pending:
		return false
	var candidate=Blueprint.new()
	if not Store.import_blueprint(candidate,path):
		return false
	if not model.decode(candidate.encode()):
		return false
	last_saved=model.encode()
	pending=false
	dirty=false
	elapsed=0.0
	return true

func discard() -> bool:
	if FileAccess.file_exists(path) and DirAccess.remove_absolute(ProjectSettings.globalize_path(path))!=OK:
		return false
	pending=false
	last_saved={}
	dirty=true
	elapsed=0.0
	return true
