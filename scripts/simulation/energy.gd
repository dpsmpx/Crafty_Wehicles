extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
var charge: Dictionary = {}
var capacities: Dictionary = {}
var enabled := true
var switch_states: Dictionary = {}
var logic_switches: Dictionary = {}
var networks: Array[Dictionary] = []
var membership: Dictionary = {}
var powered: Dictionary = {}
var dirty := true
var delivered := 0.0
var requested := 0.0

func setup(bodies: Array) -> void:
	for body in bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		for id in parts:
			var spec: Dictionary = Catalog.TYPES[parts[id]["kind"]]
			if parts[id]["kind"] == "switch":
				switch_states[id] = true
			if spec.has("capacity"):
				capacities[id] = float(spec["capacity"])
				charge[id] = capacities[id]
	dirty = true

func invalidate() -> void:
	dirty = true

func toggle_switches() -> void:
	enabled = not enabled
	dirty = true

func set_switch(id: int, closed: bool) -> void:
	if switch_states.has(id) and switch_states[id] != closed:
		switch_states[id] = closed
		dirty = true

func set_logic_switches(states: Dictionary) -> void:
	if logic_switches != states:
		logic_switches = states.duplicate()
		dirty = true

func switch_closed(id: int) -> bool:
	return enabled and bool(logic_switches.get(id, switch_states.get(id, true)))

func rebuild(bodies: Array) -> void:
	networks.clear()
	membership.clear()
	var surviving: Dictionary = {}
	for body in bodies:
		var parts: Dictionary = body.get_meta("runtime_parts", {})
		var graph: Dictionary = body.get_meta("adjacency", {})
		for id in parts:
			surviving[id] = true
		for id in parts:
			if membership.has(id) or not conductive(parts[id]["kind"], id,parts[id]):
				continue
			var index := networks.size()
			var pending: Array[int] = [id]
			var nodes: Array[int] = []
			membership[id] = index
			while not pending.is_empty():
				var current: int = pending.pop_back()
				nodes.append(current)
				for neighbor in graph.get(current, []):
					if parts.has(neighbor) and not membership.has(neighbor) and conductive(parts[neighbor]["kind"], neighbor,parts[neighbor]):
						membership[neighbor] = index
						pending.append(neighbor)
			nodes.sort()
			networks.append({"ids": nodes, "body": body, "available": 0.0, "batteries": []})
	for id in charge.keys():
		if not surviving.has(id):
			charge.erase(id)
			capacities.erase(id)
	dirty = false

func conductive(kind: String, id: int, entry: Dictionary = {}) -> bool:
	return (Catalog.TYPES[kind].get("electric",false) or (Catalog.TYPES[kind].get("weapon",false) and entry.get("weapon_config",{}).get("powered",false))) and (kind != "switch" or switch_closed(id))

func begin_tick(bodies: Array, damage, delta: float) -> void:
	if dirty:
		rebuild(bodies)
	powered.clear()
	delivered = 0.0
	requested = 0.0
	for circuit in networks:
		var parts: Dictionary = circuit["body"].get_meta("runtime_parts", {})
		var generated := 0.0
		var batteries: Array[int] = []
		for id in circuit["ids"]:
			var spec: Dictionary = Catalog.TYPES[parts[id]["kind"]]
			generated += float(spec.get("generation", 0.0)) * damage.ratio(id) * delta
			if charge.has(id):
				batteries.append(id)
		circuit["available"] = generated
		circuit["batteries"] = batteries

# Request energy in abstract game units; generation is used before storage.
func consume(id: int, amount: float) -> float:
	if amount <= 0.0:
		return 1.0
	requested += amount
	if not membership.has(id):
		powered[id] = 0.0
		return 0.0
	var circuit: Dictionary = networks[membership[id]]
	var used := minf(amount, float(circuit["available"]))
	circuit["available"] -= used
	for battery in circuit["batteries"]:
		var take := minf(amount - used, float(charge[battery]))
		charge[battery] -= take
		used += take
		if used >= amount:
			break
	delivered += used
	var ratio := clampf(used / amount, 0.0, 1.0)
	powered[id] = ratio
	return ratio

func end_tick() -> void:
	for circuit in networks:
		for battery in circuit["batteries"]:
			var take := minf(float(circuit["available"]), float(capacities[battery]) - float(charge[battery]))
			charge[battery] += take
			circuit["available"] -= take
		circuit["available"] = 0.0

func storage_ratio() -> float:
	var total := 0.0
	var capacity := 0.0
	for id in charge:
		total += float(charge[id])
		capacity += float(capacities[id])
	return total / maxf(capacity, 1.0)

func has_electric() -> bool:
	return not networks.is_empty() or not charge.is_empty()

# Called after end_tick. Generation has already charged the batteries.
# All-or-nothing withdrawal; a failed shot never consumes partial charge.
func spend_stored(id: int, amount: float, bodies: Array) -> bool:
	if not is_finite(amount) or amount<=0:
		return false
	if dirty:
		rebuild(bodies)
	if not membership.has(id):
		return false
	var circuit: Dictionary=networks[membership[id]]
	var batteries: Array[int]=[]
	var total:=0.0
	for part in circuit["ids"]:
		if charge.has(part):
			batteries.append(part)
			total+=float(charge[part])
	if total+0.000001<amount:
		return false
	var remaining:=amount
	for battery in batteries:
		var take:=minf(remaining,float(charge[battery]))
		charge[battery]-=take
		remaining-=take
		if remaining<=0.000001:
			break
	return true

# Samples only storage in the sensor's conductive component, not the whole car.
func circuit_storage_ratio(id: int) -> float:
	if not membership.has(id):
		return 0.0
	var total:=0.0
	var capacity:=0.0
	for part in networks[membership[id]]["ids"]:
		if charge.has(part):
			total+=float(charge[part])
			capacity+=float(capacities[part])
	return clampf(total/maxf(1.0,capacity),0.0,1.0)
