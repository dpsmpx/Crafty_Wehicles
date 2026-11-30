extends RefCounted

const CAPACITY := 64
var undo_stack: Array[Dictionary] = []
var redo_stack: Array[Dictionary] = []

func record(before: Dictionary, after: Dictionary) -> bool:
	if before == after:
		return false
	undo_stack.append(before.duplicate(true))
	if undo_stack.size() > CAPACITY:
		undo_stack.pop_front()
	redo_stack.clear()
	return true

func undo(model) -> bool:
	if undo_stack.is_empty():
		return false
	var current: Dictionary = model.encode()
	if not model.decode(undo_stack.back()):
		return false
	undo_stack.pop_back()
	redo_stack.append(current)
	return true

func redo(model) -> bool:
	if redo_stack.is_empty():
		return false
	var current: Dictionary = model.encode()
	if not model.decode(redo_stack.back()):
		return false
	redo_stack.pop_back()
	undo_stack.append(current)
	return true
