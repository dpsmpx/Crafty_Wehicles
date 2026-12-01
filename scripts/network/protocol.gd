extends RefCounted

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const VERSION := 16
const DEFAULT_PORT := 26740
const MAX_PLAYERS := 4
const MAX_BLUEPRINT_BYTES := 32768
const MAX_ROOM_BYTES := 150000
const MAX_REVISION := 1000000

static func valid_port(port: int) -> bool:
	return port >= 1024 and port <= 65535

static func valid_address(address: String) -> bool:
	# Direct numeric addresses only; no URL parsing or hidden web requests.
	return address.length() <= 64 and address.is_valid_ip_address()

static func clean_name(value: String) -> String:
	var result := ""
	for i in range(mini(value.length(),24)):
		var ch := value.substr(i,1)
		if ch.unicode_at(0) >= 32 and ch.unicode_at(0) != 127 and ch not in ["[","]"]:
			result += ch
	result = result.strip_edges()
	return "Player" if result.is_empty() else result

static func decode_blueprint(payload: String) -> Dictionary:
	if payload.length() > MAX_BLUEPRINT_BYTES or payload.to_utf8_buffer().size() > MAX_BLUEPRINT_BYTES:
		return {}
	var parsed: Variant = JSON.parse_string(payload)
	if not parsed is Dictionary or parsed.get("schema") != Blueprint.SCHEMA:
		return {}
	var model = Blueprint.new()
	if not model.decode(parsed):
		return {}
	return model.encode()

static func decode_room(payload: String) -> Dictionary:
	if payload.length() > MAX_ROOM_BYTES or payload.to_utf8_buffer().size() > MAX_ROOM_BYTES:
		return {}
	var parsed: Variant = JSON.parse_string(payload)
	if not parsed is Dictionary or parsed.get("version") != VERSION:
		return {}
	var rows: Variant = parsed.get("players")
	if not rows is Array or rows.size() < 1 or rows.size() > MAX_PLAYERS:
		return {}
	var result: Dictionary = {}
	for row in rows:
		if not row is Dictionary:
			return {}
		var id: Variant = row.get("id")
		var revision: Variant = row.get("revision")
		var name: Variant = row.get("name")
		var design: Variant = row.get("design")
		if not Blueprint.integer_in(id,1,2147483647) or result.has(int(id)) or not Blueprint.integer_in(revision,0,MAX_REVISION) or not name is String or name.length()>24 or not design is String:
			return {}
		var normalized: Dictionary = {}
		if not design.is_empty():
			normalized = decode_blueprint(design)
			if normalized.is_empty() or revision==0:
				return {}
		elif revision != 0:
			return {}
		result[int(id)] = {"name":clean_name(name),"revision":int(revision),"design":normalized}
	if not result.has(1):
		return {}
	return result
