extends Node3D

const Logistics = preload("res://scripts/simulation/logistics.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")

var assembly: Node3D
var loads: Array[Node3D] = []
var selected := 0
var elapsed := 0.0
var finished := false
var failed := false
var language := "en"
const LIMIT := 360.0
const ROUTE := [Vector3(0,0,15),Vector3(0,0,29),Vector3(12,0,42),Vector3(12,0,56),Vector3(0,0,70)]

static func create_world(parent: Node3D) -> void:
	Ground.solid(parent,Vector3(5,-0.5,33),Vector3(105,1,112),Color(0.43,0.53,0.36),0,"grass")
	var previous := Vector3.ZERO
	var i := 0
	for point in ROUTE:
		var goal: Vector3 = point
		var offset := goal-previous
		var surface := "mud" if i in [1,2] else "gravel"
		var color := Color(0.34,0.24,0.17) if surface == "mud" else Color(0.54,0.45,0.33)
		Ground.solid(parent,(goal+previous)*0.5+Vector3.UP*0.035,Vector3(10,0.07,offset.length()+2),color,0,surface,atan2(offset.x,offset.z))
		previous = goal
		i += 1
	for z in [20,25,32]:
		Ground.solid(parent,Vector3(-3.5,0.20,z),Vector3(1.2,0.4,2),Color(0.59,0.49,0.34),0,"mud")
	# Low rise and narrow passage, with room to bypass while learning.
	Ground.solid(parent,Vector3(12,0.32,48),Vector3(7,0.40,4),Color(0.65,0.52,0.32),-0.10,"gravel")
	Ground.solid(parent,Vector3(12,0.32,51),Vector3(7,0.40,4),Color(0.65,0.52,0.32),0.10,"gravel")
	for x in [7,17]:
		Ground.solid(parent,Vector3(x,0.55,56),Vector3(0.65,1.1,6),Color(0.56,0.48,0.38),0,"gravel")
	# Loading and unloading areas are distinct from the road.
	for x in [-3,3]:
		Ground.solid(parent,Vector3(x,0.04,70),Vector3(4.5,0.08,5),Color(0.28,0.53,0.40))

func setup(owner: Node3D) -> void:
	assembly = owner
	var decks: Array[Dictionary] = []
	# Prefer the cab and trailer decks in deterministic assembly/part order.
	for body in assembly.bodies:
		var parts: Dictionary = body.get_meta("runtime_parts",{})
		var ids: Array = parts.keys()
		ids.sort()
		for id in ids:
			var entry: Dictionary = parts[id]
			if entry["kind"] == "platform":
				var rotation := Orientation.basis(entry["yaw"])
				var up: Vector3 = body.global_basis * rotation.y
				if up.dot(Vector3.UP) > 0.95:
					var center := Vector3(entry["cell"]) + rotation * Catalog.local_center("platform")
					decks.append({"body":body,"position":body.to_global(center+rotation.y*0.94)})
	for i in range(2):
		var route: Array[Vector3] = []
		var side := -1.0 if i == 0 else 1.0
		for point in ROUTE:
			route.append(Vector3(point)+Vector3(side*1.5,0,0))
		route[-1] = Vector3(side*3.0,0,70)
		var spawn := Vector3(side*3.0,0.65,5)
		if i < decks.size():
			spawn = decks[i]["position"]
		var load := Logistics.new()
		add_child(load)
		load.language = language
		load.setup(assembly,{"register_tick":false,"platforms":true,"points":route,"radius":5.0,"final_radius":2.1,"spawn":spawn,"mass":80.0 if i==0 else 125.0,"fragility":8.0 if i==0 else 13.0,"label":str(i+1)})
		load.tool_available = tool_free.bind(load)
		loads.append(load)
	assembly.equipment_tick = step_equipment
	update_markers()

func tool_free(item: Dictionary, requester: Node3D) -> bool:
	for load in loads:
		if load != requester and not load.active.is_empty() and load.active["id"] == item["id"]:
			return false
	return true

func select_cargo() -> void:
	selected = (selected+1)%loads.size()
	update_markers()

func update_markers() -> void:
	for i in range(loads.size()):
		for marker in loads[i].markers:
			marker.visible = i == selected

func select_next() -> void:
	loads[selected].select_next()

func toggle() -> void:
	loads[selected].toggle()

func secure() -> void:
	loads[selected].request_secure()

func adjust_length(direction: int) -> void:
	loads[selected].adjust_length(direction)

func step_equipment(delta: float) -> void:
	if finished or failed:
		return
	for load in loads:
		load.step_equipment(delta)

func tick(delta: float) -> void:
	if finished or failed:
		return
	elapsed += delta
	var delivered := 0
	for load in loads:
		load.reopen_delivery()
		load.tick(delta)
		if load.failed:
			failed = true
		if load.finished:
			delivered += 1
	if elapsed > LIMIT or assembly.combat_disabled():
		failed = true
	if failed:
		for load in loads:
			load.release()
		return
	finished = delivered == loads.size()

func summary() -> String:
	var delivered := 0
	for load in loads:
		if load.finished:
			delivered += 1
	var suffix := Locale.text(" | DELIVERED",language) if finished else (Locale.text(" | CARGO LOST",language) if failed else "")
	return Locale.text("Cargo %d/%d | Delivered %d/%d | %.0f s",language) % [selected+1,loads.size(),delivered,loads.size(),elapsed] + " | " + loads[selected].summary() + suffix
