extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")

# All ordinary face contacts are rigid. An opposed pair of compatible hitch
# ports replaces that contact with an articulated edge.
static func kind(model, a: Vector3i, b: Vector3i) -> String:
	var pa: Dictionary = model.parts[a]
	var pb: Dictionary = model.parts[b]
	if Catalog.is_wheel(pa["kind"]) or Catalog.is_wheel(pb["kind"]):
		return "wheel"
	if (pa["kind"] == "coupler" and pb["kind"] == "trailer_hitch") or (pb["kind"] == "coupler" and pa["kind"] == "trailer_hitch"):
		var da := Vector3i(Orientation.basis(pa["yaw"]).z)
		var db := Vector3i(Orientation.basis(pb["yaw"]).z)
		if b - a == da and a - b == db:
			return "hitch"
	var a_type: String = Catalog.TYPES[pa["kind"]].get("actuator", "")
	var b_type: String = Catalog.TYPES[pb["kind"]].get("actuator", "")
	if (not a_type.is_empty() and pb["kind"] == "actuator_head") or (not b_type.is_empty() and pa["kind"] == "actuator_head"):
		var da := Vector3i(Orientation.basis(pa["yaw"]).z)
		var db := Vector3i(Orientation.basis(pb["yaw"]).z)
		if b - a == da and a - b == db:
			return a_type if not a_type.is_empty() else b_type
	return "rigid"

static func plan(model) -> Dictionary:
	var groups: Array[Array] = []
	var owner: Dictionary = {}
	var root := -1
	var links: Array[Dictionary] = []
	for anchor in model.parts:
		if Catalog.is_wheel(model.parts[anchor]["kind"]) or owner.has(anchor):
			continue
		var index := groups.size()
		var group: Array[Vector3i] = []
		var queue: Array[Vector3i] = [anchor]
		owner[anchor] = index
		while not queue.is_empty():
			var cell: Vector3i = queue.pop_back()
			group.append(cell)
			if model.parts[cell]["kind"] == "cab":
				root = index
			for other in model.neighbors(cell):
				if not owner.has(other) and kind(model, cell, other) == "rigid":
					owner[other] = index
					queue.append(other)
		groups.append(group)
	for anchor in model.parts:
		if not Catalog.is_wheel(model.parts[anchor]["kind"]):
			continue
		var candidates: Array[int] = []
		for other in model.neighbors(anchor):
			if owner.has(other) and not candidates.has(owner[other]):
				candidates.append(owner[other])
		if candidates.size() != 1:
			return {"error": "Wheel must belong to exactly one assembly."}
		owner[anchor] = candidates[0]
		groups[candidates[0]].append(anchor)
	for anchor in model.parts:
		var part: Dictionary = model.parts[anchor]
		if part["kind"] != "coupler" and not Catalog.TYPES[part["kind"]].has("actuator"):
			continue
		for other in model.neighbors(anchor):
			var edge := kind(model, anchor, other)
			if edge not in ["hitch", "servo", "piston"]:
				continue
			if owner[anchor] == owner[other]:
				return {"error": "Hitch is bypassed by rigid blocks."}
			links.append({"a": owner[anchor], "b": owner[other], "pivot": (Vector3(anchor) + Vector3(other)) * 0.5, "part_a": model.parts[anchor]["id"], "part_b": model.parts[other]["id"], "type": edge, "basis": Orientation.basis(part["yaw"])})
	if root < 0:
		return {"error": "Exactly one cab required."}
	if groups.size() > 9:
		return {"error": "Maximum eight articulated links."}
	var trailer_count := 0
	for link in links:
		if link["type"] == "hitch":
			trailer_count += 1
	if trailer_count > 4:
		return {"error": "Maximum four trailers per vehicle."}
	if links.size() != groups.size() - 1:
		return {"error": "Assemblies must form a connected hitch tree."}
	var visited: Dictionary = {}
	visited[root] = true
	var incoming: Dictionary = {}
	var queue_groups: Array[int] = [root]
	while not queue_groups.is_empty():
		var index: int = queue_groups.pop_back()
		for link in links:
			var next := -1
			if link["a"] == index:
				next = link["b"]
			elif link["b"] == index:
				next = link["a"]
			if next >= 0 and not visited.has(next):
				if link["type"] != "hitch" and link["a"] != index:
					return {"error": "Actuator base must face away from cab assembly."}
				incoming[next] = link["type"]
				visited[next] = true
				queue_groups.append(next)
	if visited.size() != groups.size():
		return {"error": "Assemblies must form a connected hitch tree."}
	for i in range(groups.size()):
		var wheels := 0
		var driven := 0
		var power := 0.0
		for cell in groups[i]:
			var spec: Dictionary = Catalog.TYPES[model.parts[cell]["kind"]]
			if spec.get("wheel", false):
				wheels += 1
			if spec.get("drive", false):
				driven += 1
			power += float(spec.get("power", 0.0))
		if i == root and (power <= 0.0 or driven == 0 or wheels < 2):
			return {"error": "Cab assembly requires a motor and driven wheels."}
		if i != root and incoming.get(i) == "hitch" and wheels < 2:
			return {"error": "Each trailer needs at least two wheels."}
		if i != root and incoming.get(i) != "hitch" and wheels > 0:
			return {"error": "Mechanism heads cannot carry wheels yet."}
		if i != root and (power > 0.0 or driven > 0):
			return {"error": "Trailers must be unpowered in this version."}
	return {"error": "", "groups": groups, "links": links, "root": root}
