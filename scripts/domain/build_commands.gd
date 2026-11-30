extends RefCounted

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")

static func cells(cell: Vector3i, mirror: bool) -> Array[Vector3i]:
	var result: Array[Vector3i] = [cell]
	if mirror and cell.x != 0:
		result.append(Vector3i(-cell.x, cell.y, cell.z))
	return result

static func can_place(model, cell: Vector3i, kind: String, mirror: bool) -> bool:
	var targets := cells(cell, mirror)
	if not Catalog.TYPES.has(kind) or model.parts.size() + targets.size() > Blueprint.LIMIT:
		return false
	for target in targets:
		if not Blueprint.in_bounds(target) or model.parts.has(target):
			return false
	return true

static func place(model, cell: Vector3i, kind: String, yaw: int, mirror: bool) -> bool:
	if yaw < 0 or yaw > 3 or not can_place(model, cell, kind, mirror):
		return false
	var targets := cells(cell, mirror)
	for i in range(targets.size()):
		model.add(targets[i], kind, yaw if i == 0 else posmod(-yaw, 4))
	return true

static func remove(model, cell: Vector3i, mirror: bool) -> bool:
	if not model.parts.has(cell):
		return false
	for target in cells(cell, mirror):
		model.remove(target)
	return true

static func rotate(model, cell: Vector3i, mirror: bool) -> bool:
	if not model.rotate(cell):
		return false
	var targets := cells(cell, mirror)
	if targets.size() > 1 and model.parts.has(targets[1]):
		var other: Dictionary = model.parts[targets[1]]
		other["yaw"] = posmod(int(other["yaw"]) - 1, 4)
	return true
