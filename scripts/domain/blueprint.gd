extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const LogicConfig = preload("res://scripts/domain/logic_config.gd")
const Paint=preload("res://scripts/domain/paint.gd")
const WeaponConfig=preload("res://scripts/domain/weapon_config.gd")
const WheelConfig=preload("res://scripts/domain/wheel_config.gd")
const TransmissionConfig=preload("res://scripts/domain/transmission_config.gd")
const ActuatorConfig=preload("res://scripts/domain/actuator_config.gd")
const SCHEMA = 8
const LIMIT = 128
const DIRECTIONS = [Vector3i.LEFT, Vector3i.RIGHT, Vector3i.UP, Vector3i.DOWN, Vector3i.FORWARD, Vector3i.BACK]
var parts: Dictionary = {}
var next_id: int = 1
var occupied: Dictionary = {}

static func in_bounds(cell: Vector3i) -> bool:
	return absi(cell.x) <= 16 and absi(cell.z) <= 16 and cell.y >= 0 and cell.y <= 16

static func footprint(cell: Vector3i, kind: String, yaw: int) -> Array[Vector3i]:
	var result: Array[Vector3i] = []
	var rotation := Orientation.basis(yaw)
	for offset in Catalog.offsets(kind):
		result.append(cell + Vector3i((rotation * Vector3(offset)).round()))
	return result

func anchor_at(cell: Vector3i) -> Vector3i:
	return occupied.get(cell, cell)

func has_cell(cell: Vector3i) -> bool:
	return occupied.has(cell)

func add(cell: Vector3i, kind: String, yaw: int = 0) -> bool:
	if parts.size() >= LIMIT or not Catalog.TYPES.has(kind) or yaw < 0 or yaw >= 24 or next_id > 100000000:
		return false
	var cells := footprint(cell, kind, yaw)
	for point in cells:
		if not in_bounds(point) or occupied.has(point):
			return false
	parts[cell] = {"id": next_id, "kind": kind, "yaw": yaw}
	for point in cells:
		occupied[point] = cell
	next_id += 1
	return true

func remove(cell: Vector3i) -> bool:
	if not occupied.has(cell):
		return false
	var anchor := anchor_at(cell)
	var part: Dictionary = parts[anchor]
	for point in footprint(anchor, part["kind"], part["yaw"]):
		occupied.erase(point)
	return parts.erase(anchor)

func rotate(cell: Vector3i, axis: Vector3 = Vector3.UP) -> bool:
	if not occupied.has(cell):
		return false
	var anchor := anchor_at(cell)
	var payload := encode()
	for row in payload["parts"]:
		if row["cell"] == [anchor.x, anchor.y, anchor.z]:
			row["yaw"] = Orientation.turn(row["yaw"], axis)
			break
	return decode(payload)

func clear() -> void:
	parts.clear()
	occupied.clear()
	next_id = 1

# Face contacts: each touching pair of occupied cells contributes an edge.
# The wheel backend treats wheels as leaves; explicit port types come later.
func neighbors(anchor: Vector3i) -> Array[Vector3i]:
	var result: Array[Vector3i] = []
	var part: Dictionary = parts[anchor]
	for point in footprint(anchor, part["kind"], part["yaw"]):
		for direction in DIRECTIONS:
			var adjacent: Vector3i = point + direction
			if occupied.has(adjacent):
				var other: Vector3i = occupied[adjacent]
				if other != anchor and not result.has(other):
					result.append(other)
	return result

func starter() -> void:
	clear()
	for x in range(-1, 2):
		for z in range(-1, 2):
			add(Vector3i(x, 0, z), "block")
	add(Vector3i(0, 1, 0), "cab")
	add(Vector3i(0, 1, -1), "motor")
	for x in [-2, 2]:
		add(Vector3i(x, 0, 1), "wheel_steer")
		add(Vector3i(x, 0, -1), "wheel_drive")

func drive_error() -> String:
	var cab_count: int = 0
	var drive_count: int = 0
	var wheel_count: int = 0
	var power: float = 0.0
	var root := Vector3i.ZERO
	for cell in parts:
		var kind: String = parts[cell]["kind"]
		var spec: Dictionary = Catalog.TYPES[kind]
		if kind == "cab":
			cab_count += 1
			root = cell
		if Catalog.is_wheel(kind):
			wheel_count += 1
			if int(parts[cell]["yaw"]) not in [0, 2]:
				return "Wheels must face along the vehicle axis in this version."
			var attached := false
			for neighbor in neighbors(cell):
				if not Catalog.is_wheel(parts[neighbor]["kind"]):
					attached = true
			if not attached:
				return "Each wheel needs a solid adjacent part."
		if spec.get("drive", false):
			drive_count += 1
		power += float(spec.get("power", 0.0))
	if cab_count != 1:
		return "Exactly one cab required."
	if power <= 0.0 or drive_count == 0 or wheel_count < 2:
		return "Add a motor and at least two wheels, one driven."
	var visited: Dictionary = {}
	visited[root] = true
	var queue: Array[Vector3i] = [root]
	while not queue.is_empty():
		var cell: Vector3i = queue.pop_back()
		# Wheels are leaf mechanisms, not structural bridges.
		if Catalog.is_wheel(parts[cell]["kind"]):
			continue
		for neighbor in neighbors(cell):
			if not visited.has(neighbor):
				visited[neighbor] = true
				queue.append(neighbor)
	if visited.size() != parts.size():
		return "Connect all parts to the cab using solid blocks."
	return Connections.plan(self).get("error", "")

func encode() -> Dictionary:
	var entries: Array = []
	for cell in parts:
		var part: Dictionary = parts[cell].duplicate(true)
		part["cell"] = [cell.x, cell.y, cell.z]
		entries.append(part)
	return {"schema": SCHEMA, "parts": entries, "next_id": next_id}

static func integer_in(value: Variant, low: int, high: int) -> bool:
	if typeof(value) != TYPE_INT and typeof(value) != TYPE_FLOAT:
		return false
	var number: float = float(value)
	return is_finite(number) and number >= low and number <= high and number == floor(number)

# Validate entire payload before replacing a live blueprint.
func decode(payload: Variant) -> bool:
	if not payload is Dictionary or not integer_in(payload.get("schema"), 1, SCHEMA):
		return false
	var entries: Variant = payload.get("parts")
	if not entries is Array or entries.size() > LIMIT:
		return false
	var candidate: Dictionary = {}
	var candidate_occupied: Dictionary = {}
	var max_orientation := 3 if int(payload["schema"]) == 1 else 23
	var ids: Dictionary = {}
	var max_id := 0
	for row in entries:
		if not row is Dictionary:
			return false
		var coords: Variant = row.get("cell")
		var kind: Variant = row.get("kind")
		var yaw: Variant = row.get("yaw")
		var id: Variant = row.get("id")
		if not coords is Array or coords.size() != 3 or not kind is String or not Catalog.TYPES.has(kind):
			return false
		if not integer_in(coords[0], -16, 16) or not integer_in(coords[1], 0, 16) or not integer_in(coords[2], -16, 16) or not integer_in(yaw, 0, max_orientation) or not integer_in(id, 1, 100000000):
			return false
		var cell := Vector3i(int(coords[0]), int(coords[1]), int(coords[2]))
		if candidate.has(cell) or ids.has(int(id)):
			return false
		for point in footprint(cell, kind, int(yaw)):
			if not in_bounds(point) or candidate_occupied.has(point):
				return false
			candidate_occupied[point] = cell
		candidate[cell] = {"id": int(id), "kind": kind, "yaw": int(yaw)}
		if row.has("actuator_config"):
			var actuator_config:=ActuatorConfig.normalize(kind,row["actuator_config"])
			if actuator_config.is_empty():
				return false
			if actuator_config!=ActuatorConfig.defaults():
				candidate[cell]["actuator_config"]=actuator_config
		if row.has("transmission"):
			if kind!="cab":
				return false
			var transmission:=TransmissionConfig.normalize(row["transmission"])
			if transmission.is_empty():
				return false
			if transmission!=TransmissionConfig.DEFAULT:
				candidate[cell]["transmission"]=transmission
		if row.has("wheel_config"):
			if not Catalog.is_wheel(kind):
				return false
			var wheel_config:=WheelConfig.normalize(row["wheel_config"])
			if wheel_config.is_empty():
				return false
			if wheel_config!=WheelConfig.defaults():
				candidate[cell]["wheel_config"]=wheel_config
		if row.has("weapon_config"):
			if not Catalog.TYPES[kind].get("weapon",false):
				return false
			var weapon_config:=WeaponConfig.normalize(row["weapon_config"])
			if weapon_config.is_empty():
				return false
			if weapon_config!=WeaponConfig.DEFAULT:
				candidate[cell]["weapon_config"]=weapon_config
		if row.has("paint"):
			if not Paint.valid(row["paint"]):
				return false
			if int(row["paint"])!=0:
				candidate[cell]["paint"]=int(row["paint"])
		if row.has("logic"):
			if not LogicConfig.supported(kind):
				return false
			var config := LogicConfig.normalize(row["logic"])
			if config.is_empty():
				return false
			candidate[cell]["logic"] = config
		ids[int(id)] = true
		max_id = maxi(max_id, int(id))
	var sequence: Variant = payload.get("next_id", max_id + 1)
	if not integer_in(sequence, max_id + 1, 100000001):
		return false
	parts = candidate
	occupied = candidate_occupied
	next_id = int(sequence)
	return true

func configure_logic(cell: Vector3i, config: Dictionary) -> bool:
	if not has_cell(cell):
		return false
	var anchor := anchor_at(cell)
	if not LogicConfig.supported(parts[anchor]["kind"]):
		return false
	var normalized := LogicConfig.normalize(config)
	if normalized.is_empty():
		return false
	parts[anchor]["logic"] = normalized
	return true

func paint_part(cell: Vector3i,index: int) -> bool:
	if not has_cell(cell) or not Paint.valid(index):
		return false
	var anchor:=anchor_at(cell)
	if index==0:
		parts[anchor].erase("paint")
	else:
		parts[anchor]["paint"]=index
	return true

func configure_weapon(cell: Vector3i, config: Dictionary) -> bool:
	if not has_cell(cell):
		return false
	var anchor:=anchor_at(cell)
	if not Catalog.TYPES[parts[anchor]["kind"]].get("weapon",false):
		return false
	var normalized:=WeaponConfig.normalize(config)
	if normalized.is_empty():
		return false
	if normalized==WeaponConfig.DEFAULT:
		parts[anchor].erase("weapon_config")
	else:
		parts[anchor]["weapon_config"]=normalized
	return true

func configure_wheel(cell: Vector3i,config: Dictionary) -> bool:
	if not has_cell(cell):
		return false
	var anchor:=anchor_at(cell)
	if not Catalog.is_wheel(parts[anchor]["kind"]):
		return false
	var normalized:=WheelConfig.normalize(config)
	if normalized.is_empty():
		return false
	if normalized==WheelConfig.defaults():
		parts[anchor].erase("wheel_config")
	else:
		parts[anchor]["wheel_config"]=normalized
	return true

func configure_transmission(cell: Vector3i,config: Dictionary) -> bool:
	if not has_cell(cell):
		return false
	var anchor:=anchor_at(cell)
	if parts[anchor]["kind"]!="cab":
		return false
	var normalized:=TransmissionConfig.normalize(config)
	if normalized.is_empty():
		return false
	if normalized==TransmissionConfig.DEFAULT:
		parts[anchor].erase("transmission")
	else:
		parts[anchor]["transmission"]=normalized
	return true

func configure_actuator(cell: Vector3i,config: Dictionary) -> bool:
	if not has_cell(cell):
		return false
	var anchor:=anchor_at(cell)
	var normalized:=ActuatorConfig.normalize(parts[anchor]["kind"],config)
	if normalized.is_empty():
		return false
	if normalized==ActuatorConfig.defaults():
		parts[anchor].erase("actuator_config")
	else:
		parts[anchor]["actuator_config"]=normalized
	return true
