extends RefCounted
const Catalog=preload("res://scripts/domain/catalog.gd")
const Career=preload("res://scripts/domain/career.gd")
const Locale=preload("res://scripts/ui/locale.gd")
const Logic=preload("res://scripts/domain/logic_config.gd")
const CATEGORIES:=["all","structure","drive","combat","cargo","power","mechanisms","logic","favorites"]

static func category(kind: String) -> String:
	if not Catalog.TYPES.has(kind):
		return ""
	var spec: Dictionary=Catalog.TYPES[kind]
	if spec.has("logic"):
		return "logic"
	if spec.has("actuator") or kind=="actuator_head":
		return "mechanisms"
	if spec.has("equipment") or spec.get("cargo",false) or spec.get("coupler",false) or kind=="platform":
		return "cargo"
	if spec.get("weapon",false) or spec.has("armor"):
		return "combat"
	if Catalog.is_wheel(kind) or kind=="cab" or spec.has("power"):
		return "drive"
	if spec.get("electric",false):
		return "power"
	return "structure"

static func normalize_favorites(value: Variant) -> Array[String]:
	var result: Array[String]=[]
	if not value is Array:
		return result
	for id in value:
		if id is String and Catalog.TYPES.has(id) and not result.has(id):
			result.append(id)
	return result

static func find_parts(query: String, filter: String, favorites: Array, stars: int, career: bool, available_only: bool) -> Array[String]:
	var result: Array[String]=[]
	if filter not in CATEGORIES:
		return result
	var terms:=query.strip_edges().to_lower().replace("_"," ").split(" ",false)
	for id in Catalog.TYPES:
		var cat:=category(id)
		if filter=="favorites" and not favorites.has(id):
			continue
		if filter not in ["all","favorites"] and filter!=cat:
			continue
		if available_only and not Career.available(id,stars,career):
			continue
		var name: String=Catalog.TYPES[id]["name"]
		var key: String="catalog_"+cat
		var haystack: String=(id.replace("_"," ")+" "+name+" "+Locale.text(name,"ru")+" "+Locale.text(key,"en")+" "+Locale.text(key,"ru")).to_lower()
		var matches:=true
		for term in terms:
			if not haystack.contains(term):
				matches=false
				break
		if matches:
			result.append(id)
	return result

static func describe(kind: String) -> Dictionary:
	if not Catalog.TYPES.has(kind):
		return {}
	var spec: Dictionary=Catalog.TYPES[kind]
	var result: Dictionary={"name":spec["name"],"category":category(kind),"size":Catalog.size_of(kind),"cells":Catalog.offsets(kind).size(),"mass":spec["mass"],"durability":Catalog.durability(kind),"damage_multiplier":Catalog.damage_multiplier(kind),"stars":Career.required(kind),"logic_config":Logic.supported(kind)}
	for key in ["power","capacity","generation","draw","damage","cooldown","range","magazine","reserve","reload","actuator","equipment","logic","armor","drive","steer","wheel","turret","cargo","coupler","electric"]:
		if spec.has(key):
			result[key]=spec[key]
	return result

static func details(kind: String,language: String) -> String:
	var data:=describe(kind)
	if data.is_empty():
		return ""
	var size: Vector3i=data["size"]
	var lines: PackedStringArray=[Locale.text(data["name"],language),
		Locale.text("catalog_"+data["category"],language),
		Locale.text("Size %d × %d × %d m | %d cells",language)%[size.x,size.y,size.z,data["cells"]],
		Locale.text("Mass %.1f kg | Durability %.0f",language)%[data["mass"],data["durability"]],
		Locale.text("Career requirement: %d stars",language)%data["stars"]]
	for item in [["power","Drive force %.0f (game units)"],["capacity","Storage %.0f energy units"],["generation","Generation %.1f units/s"],["draw","Consumption %.1f units/s"],["damage","Damage %.0f"],["cooldown","Shot interval %.2f s"],["range","Range %.0f m"],["magazine","Magazine %d"],["reserve","Reserve %d"],["reload","Reload %.1f s"]]:
		if data.has(item[0]):
			lines.append(Locale.text(item[1],language)%data[item[0]])
	if data.has("armor"):
		lines.append(Locale.text("Incoming damage × %.2f",language)%data["damage_multiplier"])
	if data.get("wheel",false):
		var suspension:=Catalog.wheel_profile(kind)
		lines.append(Locale.text("Suspension travel %.2f m | stiffness %.0f",language)%[suspension["travel"],suspension["stiffness"]])
		if Catalog.TYPES[kind].get("offroad",false):
			lines.append(Locale.text("Off-road grip profile",language))
		lines.append(Locale.text("Driven wheel" if data.get("drive",false) else ("Steering wheel" if data.get("steer",false) else "Free rolling wheel"),language))
	if data.has("logic"):
		var key: String="signal_"+str(data["logic"])
		var explanation:=Locale.text(key,language)
		if explanation!=key:
			lines.append(explanation)
	if data.get("electric",false):
		lines.append(Locale.text("Electrical component",language))
	if data["logic_config"]:
		lines.append(Locale.text("Configurable logic channels",language))
	if data.get("coupler",false):
		lines.append(Locale.text("Articulated trailer connection",language))
	if data.get("turret",false):
		lines.append(Locale.text("Automatic turret tracking",language))
	if data.has("actuator") or data.has("equipment"):
		lines.append(Locale.text("Powered mechanism",language))
	return "\n".join(lines)
