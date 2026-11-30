extends RefCounted

const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Store=preload("res://scripts/persistence/blueprint_store.gd")
const PATH: String="user://vehicle_library.json"
const LIMIT:=64
const MAX_BYTES:=4*1024*1024
const MAX_ID:=100000000
var path: String=PATH
var entries: Dictionary={}
var next_id:=1
var writable:=true

static func clean_name(value: String) -> String:
	var name:=value.strip_edges()
	if name.is_empty() or name.length()>48:
		return ""
	for i in range(name.length()):
		var code:=name.unicode_at(i)
		if code<32 or (code>=127 and code<=159):
			return ""
	return name

static func normalize_design(payload: Variant) -> Dictionary:
	var model=Blueprint.new()
	if not model.decode(payload):
		return {}
	var canonical: Dictionary=model.encode()
	if JSON.stringify(canonical).to_utf8_buffer().size()>Store.MAX_BYTES:
		return {}
	return canonical

func read_library() -> bool:
	# A malformed file is never silently overwritten with an empty library.
	writable=false
	if not FileAccess.file_exists(path):
		entries={}
		next_id=1
		writable=true
		return true
	var file:=FileAccess.open(path,FileAccess.READ)
	if file==null or file.get_length()>MAX_BYTES:
		return false
	var parsed: Variant=JSON.parse_string(file.get_as_text())
	file.close()
	if not parsed is Dictionary or not Blueprint.integer_in(parsed.get("schema"),1,1):
		return false
	var rows: Variant=parsed.get("entries")
	if not rows is Array or rows.size()>LIMIT:
		return false
	var staged: Dictionary={}
	var maximum:=0
	for row in rows:
		if not row is Dictionary or not Blueprint.integer_in(row.get("id"),1,MAX_ID) or not row.get("name") is String or clean_name(row["name"])!=row["name"] or row["name"].is_empty():
			return false
		var id:=int(row["id"])
		if staged.has(id):
			return false
		var design:=normalize_design(row.get("design"))
		if design.is_empty():
			return false
		staged[id]={"name":row["name"],"design":design}
		maximum=maxi(maximum,id)
	if not Blueprint.integer_in(parsed.get("next_id"),maximum+1,MAX_ID+1):
		return false
	entries=staged
	next_id=int(parsed["next_id"])
	writable=true
	return true

func commit(staged: Dictionary, sequence: int) -> bool:
	if not writable or staged.size()>LIMIT:
		return false
	var rows: Array=[]
	var ids: Array=staged.keys()
	ids.sort()
	for id in ids:
		rows.append({"id":id,"name":staged[id]["name"],"design":staged[id]["design"]})
	var payload:=JSON.stringify({"schema":1,"next_id":sequence,"entries":rows})
	if payload.to_utf8_buffer().size()>MAX_BYTES:
		return false
	var temp:=path+".tmp"
	var file:=FileAccess.open(temp,FileAccess.WRITE)
	if file==null:
		return false
	file.store_string(payload)
	file.flush()
	var error:=file.get_error()
	file.close()
	if error!=OK or DirAccess.rename_absolute(ProjectSettings.globalize_path(temp),ProjectSettings.globalize_path(path))!=OK:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(temp))
		return false
	entries=staged
	next_id=sequence
	return true

func create(name: String, payload: Variant) -> int:
	var valid_name:=clean_name(name)
	if not writable or valid_name.is_empty() or entries.size()>=LIMIT or next_id>MAX_ID:
		return 0
	var design:=normalize_design(payload)
	if design.is_empty():
		return 0
	var id:=next_id
	var staged:=entries.duplicate(true)
	staged[id]={"name":valid_name,"design":design}
	return id if commit(staged,id+1) else 0

func update(id: int, payload: Variant) -> bool:
	if not writable or not entries.has(id):
		return false
	var design:=normalize_design(payload)
	if design.is_empty():
		return false
	var staged:=entries.duplicate(true)
	staged[id]["design"]=design
	return commit(staged,next_id)

func rename_entry(id: int, name: String) -> bool:
	var valid_name:=clean_name(name)
	if not writable or not entries.has(id) or valid_name.is_empty():
		return false
	var staged:=entries.duplicate(true)
	staged[id]["name"]=valid_name
	return commit(staged,next_id)

func remove_entry(id: int) -> bool:
	if not writable or not entries.has(id):
		return false
	var staged:=entries.duplicate(true)
	staged.erase(id)
	return commit(staged,next_id)

func duplicate_entry(id: int, name: String) -> int:
	if not entries.has(id):
		return 0
	return create(name,entries[id]["design"])

func design_for(id: int) -> Dictionary:
	return entries.get(id,{}).get("design",{}).duplicate(true)

func import_text(name: String, payload: String) -> int:
	if payload.length()>Store.MAX_BYTES or payload.to_utf8_buffer().size()>Store.MAX_BYTES:
		return 0
	return create(name,JSON.parse_string(payload))

func export_text(id: int) -> String:
	var design:=design_for(id)
	return "" if design.is_empty() else JSON.stringify(design)

func search(query: String) -> Array:
	var ids: Array=[]
	var term:=query.strip_edges().to_lower()
	for id in entries:
		if term.is_empty() or String(entries[id]["name"]).to_lower().contains(term):
			ids.append(id)
	ids.sort_custom(func(a,b):
		var left: String=entries[a]["name"].to_lower()
		var right: String=entries[b]["name"].to_lower()
		return a<b if left==right else left<right
	)
	return ids
