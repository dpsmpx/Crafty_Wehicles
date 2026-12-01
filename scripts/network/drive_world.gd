extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")
const PartBatch=preload("res://scripts/ui/part_batch.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const NetworkFreight = preload("res://scripts/network/network_freight.gd")
const Convoy = preload("res://scripts/simulation/convoy.gd")
var freight: Node3D
const NetworkBattle = preload("res://scripts/network/network_battle.gd")
var battle: Node3D
const NetworkRace = preload("res://scripts/network/network_race.gd")
const TrackWorld = preload("res://scripts/simulation/track_world.gd")
var race: Node3D
var mode := "sandbox"
const SnapshotBuffer = preload("res://scripts/network/snapshot_buffer.gd")
var buffer = SnapshotBuffer.new()
var authoritative := false
var cars: Dictionary = {}
var commands: Dictionary = {}
var targets: Dictionary = {}
var replica_groups: Dictionary = {}
var root_indices: Dictionary = {}
var wheel_nodes: Dictionary = {}
var wheel_targets: Dictionary = {}
var group_parts: Dictionary = {}
var replica_batch_records: Dictionary = {}
var link_states: Dictionary = {}
var link_counts: Dictionary = {}
var debris_nodes: Dictionary = {}
var debris_targets: Dictionary = {}
var part_kinds: Dictionary = {}
var part_paints: Dictionary = {}
var last_action: Dictionary = {}
const MAX_GROUPS := 5
const MAX_WHEELS := 16
const MAX_SYNC_DEBRIS := 8
const ACTION_INTERVAL := 120
const Catalog = preload("res://scripts/domain/catalog.gd")
var visuals: Dictionary = {}
var last_surviving: Dictionary = {}
var speeds: Dictionary = {}
var integrity: Dictionary = {}
var gears: Dictionary={}
var transmission_modes: Dictionary={}
var last_tick := -1
const INPUT_TIMEOUT := 600
const INPUT_INTERVAL := 30
const SPAWN_POINTS := [Vector3(-18,1.6,0),Vector3(-6,1.6,0),Vector3(6,1.6,0),Vector3(18,1.6,0)]

static func eligible(design: Dictionary) -> bool:
	var model = Blueprint.new()
	if not model.decode(design) or not model.drive_error().is_empty():
		return false
	if Connections.plan(model)["groups"].size()>MAX_GROUPS:
		return false
	var wheels := 0
	for part in model.parts.values():
		if Catalog.is_wheel(part["kind"]):
			wheels += 1
	if wheels>MAX_WHEELS:
		return false
	for cell in model.occupied:
		if absi(cell.x)>4 or absi(cell.z)>10 or cell.y>8:
			return false
	return true

func setup(roster: Dictionary, is_host: bool, game_mode: String = "sandbox", own_id: int = 1) -> bool:
	authoritative = is_host
	mode = game_mode
	for entry in roster.values():
		if not eligible(entry["design"]):
			return false
	if mode in ["circuit","sprint","coop_freight"]:
		if mode=="coop_freight":
			Convoy.create_world(self)
		else:
			TrackWorld.create(self,mode)
		if not authoritative:
			for child in get_children():
				if child is StaticBody3D:
					child.collision_layer=0
					child.collision_mask=0
	elif authoritative:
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
		var spawn: Vector3 = SPAWN_POINTS[i] if mode in ["sandbox","pvp","teams","capture","coop_freight"] else Vector3(-5.5 if i%2==0 else 5.5,1.6,-2.0-float(i/2)*24.0)
		var plan := Connections.plan(model)
		root_indices[id] = plan["root"]
		link_counts[id] = plan["links"].size()
		link_states[id] = []
		var kinds: Dictionary = {}
		var paints: Dictionary={}
		for part in model.parts.values():
			kinds[part["id"]] = part["kind"]
			paints[part["id"]]=part.get("paint",0)
		part_kinds[id] = kinds
		part_paints[id]=paints
		transmission_modes[id]="direct"
		for part in model.parts.values():
			if part["kind"]=="cab":
				transmission_modes[id]=part.get("transmission",{}).get("mode","direct")
				break
		gears[id]=5 if transmission_modes[id]=="direct" else 1
		var body: Node3D
		if authoritative:
			var car := Assembly.new()
			add_child(car)
			if not car.setup(model,spawn):
				return false
			cars[id] = car
			if mode not in ["sandbox","coop_freight"]:
				for cluster in car.bodies:
					cluster.freeze=true
			body = car.driver
		else:
			var replica := Node3D.new()
			add_child(replica)
			cars[id] = replica
			var groups: Array[Node3D] = []
			var poses: Array[Transform3D] = []
			var parts: Dictionary = {}
			var wheels: Dictionary = {}
			var ownership: Dictionary = {}
			var all_records: Array[Dictionary]=[]
			for group in plan["groups"]:
				var cluster := Node3D.new()
				replica.add_child(cluster)
				cluster.position = spawn
				groups.append(cluster)
				poses.append(cluster.transform)
				var allowed: Dictionary = {}
				var records: Dictionary={}
				for cell in group:
					var part: Dictionary = model.parts[cell]
					var node: Node3D=Node3D.new() if PartBatch.runtime_batchable(part["kind"]) else Visuals.part(part["kind"],part.get("paint",0))
					node.position = Vector3(cell)
					node.basis = Orientation.basis(part["yaw"])
					cluster.add_child(node)
					parts[part["id"]] = node
					allowed[part["id"]] = true
					if PartBatch.runtime_batchable(part["kind"]):
						records[part["id"]]={"kind":part["kind"],"paint":part.get("paint",0),"pose":node.transform}
					if Catalog.is_wheel(part["kind"]):
						wheels[part["id"]] = node
				var batch:=PartBatch.new()
				batch.name="StaticVisualBatch"
				cluster.add_child(batch)
				batch.sync(records)
				all_records.append(records)
				ownership[groups.size()-1] = allowed
			replica_batch_records[id]=all_records
			visuals[id] = parts
			replica_groups[id] = groups
			targets[id] = poses
			wheel_nodes[id] = wheels
			wheel_targets[id] = {}
			group_parts[id] = ownership
			debris_nodes[id] = {}
			debris_targets[id] = {}
			body = groups[plan["root"]]
		var label := Label3D.new()
		label.text = roster[id]["name"]
		label.position.y = 2.7
		label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		label.font_size = 48
		body.add_child(label)
		commands[id] = {"seq":-1,"time":-10000,"throttle":0.0,"steer":0.0,"brake":true}
		speeds[id] = 0.0
		integrity[id] = 1.0
	if mode in ["circuit","sprint"]:
		race=NetworkRace.new()
		add_child(race)
		race.setup(mode,roster,authoritative,own_id)
	elif mode in ["pvp","teams","capture"]:
		battle=NetworkBattle.new()
		add_child(battle)
		battle.setup(roster,cars,authoritative,mode!="pvp",mode=="capture")
		if mode!="pvp":
			for id in cars:
				var label: Label3D=body_for(id).get_child(body_for(id).get_child_count()-1)
				label.modulate=Color(0.25,0.60,0.95) if battle.entries[id]["team"]==1 else Color(0.94,0.48,0.23)
	elif mode=="coop_freight":
		freight=NetworkFreight.new()
		add_child(freight)
		freight.setup(roster,cars,authoritative)
	return true

func body_for(id: int) -> Node3D:
	if not cars.has(id):
		return null
	return cars[id].driver if authoritative else replica_groups[id][root_indices[id]]

func remove_player(id: int) -> void:
	if is_instance_valid(freight):
		freight.disconnect_player(id)
	if is_instance_valid(battle):
		battle.disconnect_player(id,cars)
	if is_instance_valid(race):
		race.disconnect_player(id)
	buffer.remove(id)
	if cars.has(id):
		cars[id].queue_free()
		cars.erase(id)
	commands.erase(id)
	for node in debris_nodes.get(id,{}).values():
		node.queue_free()
	for table in [replica_batch_records,replica_groups,root_indices,wheel_nodes,wheel_targets,group_parts,link_states,link_counts,debris_nodes,debris_targets,part_kinds,part_paints,last_action]:
		table.erase(id)
	targets.erase(id)
	last_surviving.erase(id)
	visuals.erase(id)
	speeds.erase(id)
	integrity.erase(id)
	gears.erase(id)
	transmission_modes.erase(id)

func accept_input(id: int, seq: int, throttle: float, steer: float, brake: bool, now: int, local: bool = false, fire: bool = false) -> bool:
	if not authoritative or not commands.has(id) or seq<0 or seq>2147483647 or not is_finite(throttle) or not is_finite(steer) or absf(throttle)>1 or absf(steer)>1:
		return false
	var old: Dictionary = commands[id]
	if seq<=int(old["seq"]) or (not local and now-int(old["time"])<INPUT_INTERVAL):
		return false
	commands[id] = {"seq":seq,"time":now,"throttle":throttle,"steer":steer,"brake":brake,"fire":fire}
	return true

func step_host(delta: float, now: int) -> void:
	for id in cars:
		var car: Node3D = cars[id]
		var command: Dictionary = commands[id]
		var body: VehicleBody3D = car.driver
		car.step_damage(delta)
		if (is_instance_valid(freight) and freight.blocked()) or (is_instance_valid(battle) and battle.blocked(id)) or (is_instance_valid(race) and race.blocked(id)) or now-int(command["time"])>INPUT_TIMEOUT or car.combat_disabled() or body.global_position.y < -8.0:
			car.apply_input(0,0,true,delta)
		else:
			car.apply_input(command["throttle"],command["steer"],command["brake"],delta)
		speeds[id] = body.linear_velocity.length()
		gears[id]=car.transmission.displayed_gear
		integrity[id] = car.damage.total_ratio()
		link_states[id] = encode_links(car)
	if is_instance_valid(race):
		race.tick(delta,cars)
	if is_instance_valid(battle):
		battle.tick(delta,cars,commands,now)
	if is_instance_valid(freight):
		freight.tick(delta)

func encode_links(car) -> Array:
	var result: Array = []
	for link in car.link_states:
		result.append({"broken":link["broken"],"position":float(link["position"]),"target":float(link["target"])})
	return result

func pose(node: Node3D) -> Array:
	return [node.global_position,node.global_basis.get_rotation_quaternion()]

func snapshot() -> Array:
	var rows: Array = []
	for id in cars:
		var car: Node3D = cars[id]
		var groups: Array = []
		for body in car.bodies:
			var surviving: Array = body.get_meta("runtime_parts",{}).keys()
			var wheels: Array = []
			for part in body.get_meta("runtime_parts",{}).values():
				var wheel: VehicleWheel3D = part["wheel"]
				if is_instance_valid(wheel):
					wheels.append([part["id"],wheel.position,wheel.basis.get_rotation_quaternion()])
			groups.append({"pose":pose(body),"parts":surviving,"wheels":wheels})
		var fragments: Array = []
		for i in range(mini(car.debris.size(),MAX_SYNC_DEBRIS)):
			var fragment: RigidBody3D = car.debris[i]
			if is_instance_valid(fragment):
				fragments.append([int(fragment.get_meta("part_id")),fragment.global_position,fragment.global_basis.get_rotation_quaternion()])
		rows.append({"id":id,"groups":groups,"velocity":car.driver.linear_velocity,"health":integrity[id],"gear":car.transmission.displayed_gear,"links":encode_links(car),"debris":fragments})
	return rows

static func valid_pose(value: Variant, max_position: float = 100000.0) -> bool:
	if not value is Array or value.size()!=2:
		return false
	var pos: Variant = value[0]
	var rot: Variant = value[1]
	return pos is Vector3 and pos.is_finite() and pos.length()<=max_position and rot is Quaternion and rot.is_finite() and absf(rot.length()-1.0)<=0.02

static func transform_of(value: Array) -> Transform3D:
	var q: Quaternion = value[1]
	return Transform3D(Basis(q.normalized()),value[0])

func receive_snapshot(tick: int, rows: Array) -> bool:
	if authoritative or tick<=last_tick or rows.size()>4:
		return false
	var staged: Dictionary = {}
	for row in rows:
		if not row is Dictionary:
			return false
		var id: Variant = row.get("id")
		var vel: Variant = row.get("velocity")
		var hp: Variant = row.get("health")
		var gear: Variant=row.get("gear")
		var groups: Variant = row.get("groups")
		var links: Variant = row.get("links")
		var fragments: Variant = row.get("debris")
		if not id is int or not cars.has(id) or staged.has(id) or not vel is Vector3 or not vel.is_finite() or vel.length()>1000:
			return false
		if not (hp is float or hp is int) or not is_finite(float(hp)) or hp<0 or hp>1 or not groups is Array or groups.size()!=replica_groups[id].size() or not links is Array or links.size()!=link_counts[id] or not fragments is Array or fragments.size()>MAX_SYNC_DEBRIS:
			return false
		if not gear is int or gear< -1 or gear>5 or (transmission_modes[id]=="direct" and gear!=5) or (transmission_modes[id]!="direct" and gear==5):
			return false
		var surviving: Dictionary = {}
		var poses: Array[Transform3D] = []
		var wheels: Dictionary = {}
		for i in range(groups.size()):
			var group: Variant = groups[i]
			if not group is Dictionary or not valid_pose(group.get("pose")):
				return false
			var parts: Variant = group.get("parts")
			var wheel_rows: Variant = group.get("wheels")
			if not parts is Array or parts.size()>128 or not wheel_rows is Array or wheel_rows.size()>MAX_WHEELS:
				return false
			for part in parts:
				if not part is int or not group_parts[id][i].has(part) or surviving.has(part):
					return false
				surviving[part] = true
			for wheel in wheel_rows:
				if not wheel is Array or wheel.size()!=3 or not wheel[0] is int or not surviving.has(wheel[0]) or not group_parts[id][i].has(wheel[0]) or not wheel_nodes[id].has(wheel[0]) or wheels.has(wheel[0]) or not valid_pose([wheel[1],wheel[2]],32.0):
					return false
				wheels[wheel[0]] = transform_of([wheel[1],wheel[2]])
			poses.append(transform_of(group["pose"]))
		for link in links:
			if not link is Dictionary or not link.get("broken") is bool:
				return false
			for field in ["position","target"]:
				var value: Variant = link.get(field)
				if not (value is float or value is int) or not is_finite(float(value)) or absf(float(value))>100000:
					return false
		var debris: Dictionary = {}
		for fragment in fragments:
			if not fragment is Array or fragment.size()!=3 or not fragment[0] is int or not part_kinds[id].has(fragment[0]) or surviving.has(fragment[0]) or debris.has(fragment[0]) or not valid_pose([fragment[1],fragment[2]]):
				return false
			debris[fragment[0]] = transform_of([fragment[1],fragment[2]])
		staged[id] = {"poses":poses,"velocity":vel,"speed":vel.length(),"health":float(hp),"gear":gear,"parts":surviving,"wheels":wheels,"links":links,"debris":debris}
	last_tick = tick
	buffer.push(tick,staged,Time.get_ticks_msec())
	for id in staged:
		var entry: Dictionary = staged[id]
		targets[id] = entry["poses"]
		speeds[id] = entry["speed"]
		integrity[id] = entry["health"]
		gears[id]=entry["gear"]
		link_states[id] = entry["links"]
		wheel_targets[id] = entry["wheels"]
		if last_surviving.get(id,{})!=entry["parts"]:
			for part in visuals[id]:
				var node: Node3D=visuals[id][part]
				var alive: bool=entry["parts"].has(part)
				if node.visible!=alive:
					node.visible=alive
			for i in range(replica_groups[id].size()):
				var records: Dictionary={}
				for part in replica_batch_records[id][i]:
					if entry["parts"].has(part):
						records[part]=replica_batch_records[id][i][part]
				var batch: Node3D=replica_groups[id][i].get_node("StaticVisualBatch")
				batch.sync(records)
			last_surviving[id]=entry["parts"]
		for part in debris_nodes[id].keys():
			if not entry["debris"].has(part):
				debris_nodes[id][part].queue_free()
				debris_nodes[id].erase(part)
		for part in entry["debris"]:
			if not debris_nodes[id].has(part):
				var wrapper := Node3D.new()
				var kind: String = part_kinds[id][part]
				var mesh := Visuals.part(kind,part_paints[id].get(part,0))
				mesh.position = -Catalog.local_center(kind)
				wrapper.add_child(mesh)
				add_child(wrapper)
				wrapper.global_transform = entry["debris"][part]
				debris_nodes[id][part] = wrapper
		debris_targets[id] = entry["debris"]
	return true

func interpolate(delta: float) -> void:
	if is_instance_valid(freight):
		freight.interpolate(delta)
	if is_instance_valid(battle):
		battle.weapons.advance(delta)
	if authoritative:
		return
	var sample: Dictionary = buffer.advance(delta)
	if sample.is_empty():
		return
	var weight := 1.0-exp(-20.0*delta)
	var alpha: float = sample["alpha"]
	for id in targets:
		var b: Dictionary = sample["b"].get(id,{})
		if b.is_empty():
			continue
		var a: Dictionary = sample["a"].get(id,b)
		for i in range(replica_groups[id].size()):
			var body: Node3D = replica_groups[id][i]
			var pa: Transform3D = a["poses"][i]
			var pb: Transform3D = b["poses"][i]
			var target := pa.interpolate_with(pb,alpha)
			# Extrapolate the entire assembly by cab velocity for at most 100 ms,
			# preserving its last relative articulation. Freeze after that.
			target.origin += Vector3(b["velocity"])*float(sample["extra"])
			body.transform = body.transform.interpolate_with(target,weight)
		for part in b["wheels"]:
			var node: Node3D = wheel_nodes[id][part]
			var wa: Transform3D = a["wheels"].get(part,b["wheels"][part])
			node.transform = node.transform.interpolate_with(wa.interpolate_with(b["wheels"][part],alpha),weight)
		for part in debris_targets[id]:
			var node: Node3D = debris_nodes[id][part]
			var db: Transform3D = b["debris"].get(part,debris_targets[id][part])
			var da: Transform3D = a["debris"].get(part,db)
			node.global_transform = node.global_transform.interpolate_with(da.interpolate_with(db,alpha),weight)

func action(id: int, command: String, now: int) -> bool:
	if not authoritative or not cars.has(id) or (is_instance_valid(battle) and battle.blocked(id)) or (is_instance_valid(race) and race.blocked(id)) or now-int(last_action.get(id,-10000))<ACTION_INTERVAL:
		return false
	if command in NetworkFreight.ACTIONS:
		if not is_instance_valid(freight):
			return false
		last_action[id]=now
		return freight.action(id,command)
	if command=="weapon_group":
		if not is_instance_valid(battle):
			return false
		last_action[id]=now
		return battle.cycle_group(id,cars)
	if command=="reload":
		if not is_instance_valid(battle):
			return false
		last_action[id]=now
		return battle.reload(id,cars)
	if command in ["gear_up","gear_down"]:
		if (is_instance_valid(freight) and freight.blocked()) or cars[id].combat_disabled():
			return false
		last_action[id]=now
		return cars[id].shift_gear(1 if command=="gear_up" else -1)
	if command not in ["hitch","select","up","down","power","switch_select","switch_toggle","channel","signal"]:
		return false
	var car: Node3D = cars[id]
	if car.combat_disabled():
		return false
	last_action[id] = now
	match command:
		"hitch":
			return car.toggle_hitch()
		"select":
			car.select_actuator(1)
		"up":
			car.adjust_actuator(1)
		"down":
			car.adjust_actuator(-1)
		"power":
			car.energy.toggle_switches()
		"switch_select":
			car.select_switch()
		"switch_toggle":
			car.toggle_selected_switch()
		"channel":
			car.set_meta("network_channel",int(car.get_meta("network_channel",1))%16+1)
		"signal":
			car.automation.toggle_input(int(car.get_meta("network_channel",1)))
	return true
