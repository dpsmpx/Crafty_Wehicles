extends RefCounted

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")

static func cells(cell: Vector3i, mirror: bool) -> Array[Vector3i]:
	var result: Array[Vector3i] = [cell]
	if mirror and cell.x != 0:
		result.append(Vector3i(-cell.x, cell.y, cell.z))
	return result

static func can_place(model, cell: Vector3i, kind: String, mirror: bool, yaw: int = 0) -> bool:
	var targets := cells(cell, mirror)
	if not Catalog.TYPES.has(kind) or yaw < 0 or yaw >= 24 or model.parts.size() + targets.size() > Blueprint.LIMIT or model.next_id + targets.size() - 1 > 100000000:
		return false
	var reserved: Dictionary = {}
	for i in range(targets.size()):
		for point in Blueprint.footprint(targets[i], kind, yaw if i == 0 else Orientation.mirrored(yaw)):
			if not Blueprint.in_bounds(point) or model.has_cell(point) or reserved.has(point):
				return false
			reserved[point] = true
	return true

static func place(model, cell: Vector3i, kind: String, yaw: int, mirror: bool) -> bool:
	if not can_place(model, cell, kind, mirror, yaw):
		return false
	var targets := cells(cell, mirror)
	for i in range(targets.size()):
		model.add(targets[i], kind, yaw if i == 0 else Orientation.mirrored(yaw))
	return true

static func remove(model, cell: Vector3i, mirror: bool) -> bool:
	if not model.has_cell(cell):
		return false
	var anchor: Vector3i = model.anchor_at(cell)
	for target in cells(anchor, mirror):
		if model.parts.has(target):
			model.remove(target)
	return true

static func rotate(model, cell: Vector3i, mirror: bool, axis: Vector3 = Vector3.UP) -> bool:
	if not model.has_cell(cell):
		return false
	var anchor: Vector3i = model.anchor_at(cell)
	var targets := cells(anchor, mirror)
	var payload: Dictionary = model.encode()
	for row in payload["parts"]:
		var p := Vector3i(row["cell"][0], row["cell"][1], row["cell"][2])
		if p == targets[0]:
			row["yaw"] = Orientation.turn(row["yaw"], axis)
		elif targets.size() > 1 and p == targets[1]:
			var mirrored_axis := Vector3(-axis.x, axis.y, axis.z)
			row["yaw"] = Orientation.turn(row["yaw"], mirrored_axis, -1)
	return model.decode(payload)

static func paint(model,cell: Vector3i,index: int,mirror: bool) -> bool:
	if not model.has_cell(cell) or not Blueprint.Paint.valid(index):
		return false
	var anchor: Vector3i=model.anchor_at(cell)
	var changed:=false
	for target in cells(anchor,mirror):
		if model.parts.has(target) and int(model.parts[target].get("paint",0))!=index:
			model.paint_part(target,index)
			changed=true
	return changed

static func tune_wheel(model,cell: Vector3i,config: Dictionary,mirror: bool) -> bool:
	if not model.has_cell(cell):
		return false
	var anchor: Vector3i=model.anchor_at(cell)
	if not Catalog.is_wheel(model.parts[anchor]["kind"]):
		return false
	var normalized:=Blueprint.WheelConfig.normalize(config)
	if normalized.is_empty():
		return false
	var before: Dictionary=model.encode()
	for target in cells(anchor,mirror):
		if model.parts.has(target) and Catalog.is_wheel(model.parts[target]["kind"]):
			model.configure_wheel(target,normalized)
	return model.encode()!=before
