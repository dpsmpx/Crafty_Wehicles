extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
var authoritative := false
var cars: Dictionary = {}
var commands: Dictionary = {}
var targets: Dictionary = {}
var visuals: Dictionary = {}
var speeds: Dictionary = {}
var integrity: Dictionary = {}
var last_tick := -1
const INPUT_TIMEOUT := 600
const INPUT_INTERVAL := 30
const SPAWN_POINTS := [Vector3(-18,1.6,0),Vector3(-6,1.6,0),Vector3(6,1.6,0),Vector3(18,1.6,0)]

static func eligible(design: Dictionary) -> bool:
	var model = Blueprint.new()
	if not model.decode(design) or not model.drive_error().is_empty():
		return false
	if Connections.plan(model)["groups"].size()!=1:
		return false
	for cell in model.occupied:
		if absi(cell.x)>4 or absi(cell.z)>5 or cell.y>6:
			return false
	return true

func setup(roster: Dictionary, is_host: bool) -> bool:
	authoritative = is_host
	for entry in roster.values():
		if not eligible(entry["design"]):
			return false
	if authoritative:
		Ground.solid(self,Vector3(0,-0.5,20),Vector3(140,1,140),Color(0.36,0.49,0.40),0,"asphalt")
		for x in [-24,0,24]:
			Ground.solid(self,Vector3(x,0.35,30),Vector3(3,0.7,4),Color(0.66,0.51,0.30),0,"gravel")
	else:
		var floor_mesh := Visuals.box(Vector3(140,1,140),Color(0.36,0.49,0.40))
		floor_mesh.position = Vector3(0,-0.5,20)
		add_child(floor_mesh)
		for x in [-24,0,24]:
			var obstacle := Visuals.box(Vector3(3,0.7,4),Color(0.66,0.51,0.30))
			obstacle.position = Vector3(x,0.35,30)
			add_child(obstacle)
	var ids: Array = roster.keys()
	ids.sort()
	for i in range(ids.size()):
		var id: int = ids[i]
		var model = Blueprint.new()
		model.decode(roster[id]["design"])
		var spawn: Vector3 = SPAWN_POINTS[i]
		var body: Node3D
		if authoritative:
			var car := Assembly.new()
			add_child(car)
			if not car.setup(model,spawn):
				return false
			cars[id] = car
			body = car.driver
		else:
			body = Node3D.new()
			add_child(body)
			body.position = spawn
			var parts: Dictionary = {}
			for cell in model.parts:
				var part: Dictionary = model.parts[cell]
				var node := Visuals.part(part["kind"])
				node.position = Vector3(cell)
				node.basis = Orientation.basis(part["yaw"])
				body.add_child(node)
				parts[part["id"]] = node
			visuals[id] = parts
			cars[id] = body
			targets[id] = body.transform
		var label := Label3D.new()
		label.text = roster[id]["name"]
		label.position.y = 2.7
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.font_size = 48
		body.add_child(label)
		commands[id] = {"seq":-1,"time":-10000,"throttle":0.0,"steer":0.0,"brake":true}
		speeds[id] = 0.0
		integrity[id] = 1.0
	return true

func body_for(id: int) -> Node3D:
	if not cars.has(id):
		return null
	return cars[id].driver if authoritative else cars[id]

func remove_player(id: int) -> void:
	if cars.has(id):
		cars[id].queue_free()
		cars.erase(id)
	commands.erase(id)
	targets.erase(id)
	visuals.erase(id)
	speeds.erase(id)
	integrity.erase(id)

func accept_input(id: int, seq: int, throttle: float, steer: float, brake: bool, now: int, local: bool = false) -> bool:
	if not authoritative or not commands.has(id) or seq<0 or seq>2147483647 or not is_finite(throttle) or not is_finite(steer) or absf(throttle)>1 or absf(steer)>1:
		return false
	var old: Dictionary = commands[id]
	if seq<=int(old["seq"]) or (not local and now-int(old["time"])<INPUT_INTERVAL):
		return false
	commands[id] = {"seq":seq,"time":now,"throttle":throttle,"steer":steer,"brake":brake}
	return true

func step_host(delta: float, now: int) -> void:
	for id in cars:
		var car: Node3D = cars[id]
		var command: Dictionary = commands[id]
		var body: VehicleBody3D = car.driver
		car.step_damage(delta)
		if now-int(command["time"])>INPUT_TIMEOUT or car.combat_disabled() or body.global_position.y < -8.0:
			car.apply_input(0,0,true,delta)
		else:
			car.apply_input(command["throttle"],command["steer"],command["brake"],delta)
		speeds[id] = body.linear_velocity.length()
		integrity[id] = car.damage.total_ratio()

func snapshot() -> Array:
	var rows: Array = []
	for id in cars:
		var body: VehicleBody3D = cars[id].driver
		var surviving: Array = body.get_meta("runtime_parts",{}).keys()
		rows.append({"id":id,"position":body.global_position,"rotation":body.global_basis.get_rotation_quaternion(),"velocity":body.linear_velocity,"health":integrity[id],"parts":surviving})
	return rows

func receive_snapshot(tick: int, rows: Array) -> bool:
	if authoritative or tick<=last_tick or rows.size()>4:
		return false
	var staged: Dictionary = {}
	for row in rows:
		if not row is Dictionary:
			return false
		var id: Variant = row.get("id")
		var pos: Variant = row.get("position")
		var rot: Variant = row.get("rotation")
		var vel: Variant = row.get("velocity")
		var hp: Variant = row.get("health")
		var parts: Variant = row.get("parts")
		if not id is int or not cars.has(id) or staged.has(id) or not pos is Vector3 or not pos.is_finite() or pos.length()>100000 or not rot is Quaternion or not rot.is_finite() or absf(rot.length()-1)>0.02 or not vel is Vector3 or not vel.is_finite() or vel.length()>1000:
			return false
		if not (hp is float or hp is int) or not is_finite(float(hp)) or hp<0 or hp>1 or not parts is Array or parts.size()>128:
			return false
		var surviving: Dictionary = {}
		for part in parts:
			if not part is int or not visuals[id].has(part) or surviving.has(part):
				return false
			surviving[part] = true
		staged[id] = {"transform":Transform3D(Basis(rot.normalized()),pos),"speed":vel.length(),"health":float(hp),"parts":surviving}
	last_tick = tick
	for id in staged:
		var entry: Dictionary = staged[id]
		targets[id] = entry["transform"]
		speeds[id] = entry["speed"]
		integrity[id] = entry["health"]
		for part in visuals[id]:
			visuals[id][part].visible = entry["parts"].has(part)
	return true

func interpolate(delta: float) -> void:
	if authoritative:
		return
	for id in targets:
		var body: Node3D = cars[id]
		var target: Transform3D = targets[id]
		body.transform = body.transform.interpolate_with(target,1.0-exp(-12.0*delta))
