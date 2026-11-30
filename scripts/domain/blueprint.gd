extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const SCHEMA = 1
const LIMIT = 128
const DIRECTIONS = [Vector3i.LEFT, Vector3i.RIGHT, Vector3i.UP, Vector3i.DOWN, Vector3i.FORWARD, Vector3i.BACK]
var parts: Dictionary = {}
var next_id: int = 1

static func in_bounds(cell: Vector3i) -> bool:
	return absi(cell.x) <= 16 and absi(cell.z) <= 16 and cell.y >= 0 and cell.y <= 16

func add(cell: Vector3i, kind: String, yaw: int = 0) -> bool:
	if not in_bounds(cell) or parts.has(cell) or parts.size() >= LIMIT or not Catalog.TYPES.has(kind) or yaw < 0 or yaw > 3:
		return false
	parts[cell] = {"id": next_id, "kind": kind, "yaw": yaw}
	next_id += 1
	return true

func remove(cell: Vector3i) -> bool:
	return parts.erase(cell)

func rotate(cell: Vector3i) -> bool:
	if not parts.has(cell):
		return false
	parts[cell]["yaw"] = (int(parts[cell]["yaw"]) + 1) % 4
	return true

func clear() -> void:
	parts.clear()
	next_id = 1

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
			if int(parts[cell]["yaw"]) % 2 != 0:
				return "Wheels must face along the vehicle axis in this version."
			var attached := false
			for direction in DIRECTIONS:
				var neighbor: Vector3i = cell + direction
				if parts.has(neighbor) and not Catalog.is_wheel(parts[neighbor]["kind"]):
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
		for direction in DIRECTIONS:
			var neighbor: Vector3i = cell + direction
			if parts.has(neighbor) and not visited.has(neighbor):
				visited[neighbor] = true
				queue.append(neighbor)
	if visited.size() != parts.size():
		return "Connect all parts to the cab using solid blocks."
	return ""

func encode() -> Dictionary:
	var entries: Array = []
	for cell in parts:
		var part: Dictionary = parts[cell].duplicate()
		part["cell"] = [cell.x, cell.y, cell.z]
		entries.append(part)
	return {"schema": SCHEMA, "parts": entries}

static func integer_in(value: Variant, low: int, high: int) -> bool:
	if typeof(value) != TYPE_INT and typeof(value) != TYPE_FLOAT:
		return false
	var number: float = float(value)
	return is_finite(number) and number >= low and number <= high and number == floor(number)

# Validate entire payload before replacing a live blueprint.
func decode(payload: Variant) -> bool:
	if not payload is Dictionary or not integer_in(payload.get("schema"), SCHEMA, SCHEMA):
		return false
	var entries: Variant = payload.get("parts")
	if not entries is Array or entries.size() > LIMIT:
		return false
	var candidate: Dictionary = {}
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
		if not integer_in(coords[0], -16, 16) or not integer_in(coords[1], 0, 16) or not integer_in(coords[2], -16, 16) or not integer_in(yaw, 0, 3) or not integer_in(id, 1, 100000000):
			return false
		var cell := Vector3i(int(coords[0]), int(coords[1]), int(coords[2]))
		if candidate.has(cell) or ids.has(int(id)):
			return false
		candidate[cell] = {"id": int(id), "kind": kind, "yaw": int(yaw)}
		ids[int(id)] = true
		max_id = maxi(max_id, int(id))
	parts = candidate
	next_id = max_id + 1
	return true
