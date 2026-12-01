extends RefCounted

const Blueprint = preload("res://scripts/domain/blueprint.gd")
var entries: Array[Dictionary] = []

func copy_box(model, a: Vector3i, b: Vector3i) -> int:
	entries.clear()
	var lo := Vector3i(mini(a.x,b.x), mini(a.y,b.y), mini(a.z,b.z))
	var hi := Vector3i(maxi(a.x,b.x), maxi(a.y,b.y), maxi(a.z,b.z))
	for cell in model.parts:
		if cell.x >= lo.x and cell.x <= hi.x and cell.y >= lo.y and cell.y <= hi.y and cell.z >= lo.z and cell.z <= hi.z:
			var data: Dictionary = model.parts[cell]
			entries.append({"offset": cell - lo, "kind": data["kind"], "yaw": data["yaw"], "logic": data.get("logic", {}).duplicate(true), "paint":data.get("paint",0),"weapon_config":data.get("weapon_config",{}).duplicate(true),"wheel_config":data.get("wheel_config",{}).duplicate(true),"transmission":data.get("transmission",{}).duplicate(true),"actuator_config":data.get("actuator_config",{}).duplicate(true)})
	return entries.size()

func paste(model, origin: Vector3i) -> bool:
	if entries.is_empty() or model.parts.size() + entries.size() > Blueprint.LIMIT:
		return false
	var candidate = Blueprint.new()
	if not candidate.decode(model.encode()):
		return false
	for item in entries:
		if not candidate.add(origin + item["offset"], item["kind"], item["yaw"]):
			return false
		if not candidate.paint_part(origin+item["offset"],item.get("paint",0)):
			return false
		if not item.get("actuator_config",{}).is_empty() and not candidate.configure_actuator(origin+item["offset"],item["actuator_config"]):
			return false
		if not item.get("transmission",{}).is_empty() and not candidate.configure_transmission(origin+item["offset"],item["transmission"]):
			return false
		if not item.get("wheel_config",{}).is_empty() and not candidate.configure_wheel(origin+item["offset"],item["wheel_config"]):
			return false
		if not item.get("weapon_config",{}).is_empty() and not candidate.configure_weapon(origin+item["offset"],item["weapon_config"]):
			return false
		if not item["logic"].is_empty():
			if not candidate.configure_logic(origin + item["offset"], item["logic"]):
				return false
	return model.decode(candidate.encode())
