extends Node3D
const Logistics = preload("res://scripts/simulation/logistics.gd")
const Convoy = preload("res://scripts/simulation/convoy.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const LIMIT := 360.0
const CARGO_COUNT := 2
const ACTIONS := ["cargo","tool","attach","secure","reel_in","reel_out"]
var authoritative := false
var cars: Dictionary = {}
var members: Dictionary = {}
var tools: Dictionary = {}
var selections: Dictionary = {}
var loads: Array[Node3D] = []
var owners: Array[int] = [0,0]
var crate_nodes: Array[Node3D] = []
var targets: Array[Transform3D] = []
var cables: Array[MeshInstance3D] = []
var marker_sets: Array = []
var rows: Array = []
var elapsed := 0.0
var finished := false
var failed := false
var received := -1

static func route(index: int) -> Array[Vector3]:
	var points: Array[Vector3]=[]
	var side: float=-1.0 if index==0 else 1.0
	for point in Convoy.ROUTE:
		points.append(Vector3(point)+Vector3(side*1.5,0,0))
	points[-1]=Vector3(side*3.0,0,70)
	return points

func setup(roster: Dictionary, assemblies: Dictionary, host: bool) -> void:
	authoritative=host
	cars=assemblies
	for id in roster:
		members[id]=true
		selections[id]={"cargo":0,"tool":0,"name":"-"}
		if host:
			tools[id]=Logistics.collect_equipment(cars[id],true)
			cars[id].equipment_tick=step_equipment.bind(id)
			update_tool_name(id)
	for i in range(CARGO_COUNT):
		var spawn:=Vector3(-3.0 if i==0 else 3.0,0.65,5)
		var points:=route(i)
		rows.append({"owner":0,"type":"","index":0,"integrity":100.0,"finished":false,"failed":false,"length":0.0,"pose":[spawn,Quaternion.IDENTITY],"anchor":spawn})
		if host:
			var load:=Logistics.new()
			add_child(load)
			load.setup(cars.values()[0],{"register_tick":false,"manual_only":true,"platforms":true,"points":points,"radius":5.0,"final_radius":2.1,"spawn":spawn,"mass":80.0 if i==0 else 125.0,"fragility":8.0 if i==0 else 13.0,"label":str(i+1)})
			load.tool_available=tool_free.bind(i)
			loads.append(load)
			crate_nodes.append(load.crate)
			marker_sets.append(load.markers)
		else:
			var crate:=Node3D.new()
			add_child(crate)
			crate.position=spawn
			var mesh:=Visuals.part("cargo")
			mesh.scale=Vector3.ONE*1.1
			crate.add_child(mesh)
			var label:=Label3D.new()
			label.text=str(i+1)
			label.position.y=0.95
			label.font_size=64
			label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
			crate.add_child(label)
			crate_nodes.append(crate)
			targets.append(crate.transform)
			var beam:=Visuals.box(Vector3(0.045,0.045,1),Color(0.88,0.71,0.34))
			beam.visible=false
			add_child(beam)
			cables.append(beam)
			var markers: Array[MeshInstance3D]=[]
			for point in points:
				var marker:=Visuals.box(Vector3(4,0.035,4),Color(0.32,0.48,0.56))
				marker.position=point+Vector3.UP*0.065
				add_child(marker)
				markers.append(marker)
			marker_sets.append(markers)
	refresh_markers()

func update_tool_name(id: int) -> void:
	var list: Array=tools[id]
	var selection: Dictionary=selections[id]
	selection["name"]="-" if list.is_empty() else list[selection["tool"]]["type"]

func tool_free(item: Dictionary, index: int) -> bool:
	for i in range(loads.size()):
		var active: Dictionary=loads[i].active
		if i!=index and not active.is_empty() and active["body"]==item["body"] and active["id"]==item["id"]:
			return false
	return true

func action(id: int, command: String) -> bool:
	if not authoritative or finished or failed or not cars.has(id) or not selections.has(id) or cars[id].combat_disabled() or command not in ACTIONS:
		return false
	var choice: Dictionary=selections[id]
	var list: Array=tools[id]
	if command=="cargo":
		choice["cargo"]=(int(choice["cargo"])+1)%CARGO_COUNT
		return true
	if command=="tool":
		if list.is_empty():
			return false
		choice["tool"]=(int(choice["tool"])+1)%list.size()
		update_tool_name(id)
		return true
	var i: int=choice["cargo"]
	var load: Node3D=loads[i]
	if load.finished or load.failed or (owners[i]!=0 and owners[i]!=id):
		return false
	if command in ["reel_in","reel_out"]:
		if owners[i]!=id or load.active.get("type")!="winch":
			return false
		load.adjust_length(-1 if command=="reel_in" else 1)
		return true
	if list.is_empty():
		return false
	owners[i]=id
	load.assembly=cars[id]
	load.equipment.assign(list)
	load.selected=choice["tool"]
	if command=="secure":
		load.request_secure()
	else:
		load.toggle()
	return true

func step_equipment(delta: float,id: int) -> void:
	if finished or failed:
		return
	for i in range(loads.size()):
		if owners[i]!=id:
			continue
		var load: Node3D=loads[i]
		if not cars.has(id) or cars[id].combat_disabled():
			release_owner(i)
			continue
		load.step_equipment(delta)
		if load.active.is_empty():
			owners[i]=0

func release_owner(i: int) -> void:
	var load: Node3D=loads[i]
	load.release()
	load.pending_toggle=false
	load.pending_secure=false
	load.pending_length=0.0
	owners[i]=0

func disconnect_player(id: int) -> void:
	if not authoritative:
		return
	for i in range(loads.size()):
		if owners[i]==id:
			release_owner(i)
	if cars.has(id):
		cars[id].equipment_tick=Callable()
	tools.erase(id)
	# Keep selection metadata for stable roster validation on clients.

func blocked() -> bool:
	return finished or failed

func tick(delta: float) -> void:
	if not authoritative or blocked():
		return
	elapsed=minf(LIMIT,elapsed+delta)
	var delivered:=0
	var alive:=0
	for car in cars.values():
		if not car.combat_disabled() and car.driver.global_position.y>=-10:
			alive+=1
	for i in range(loads.size()):
		var load: Node3D=loads[i]
		load.reopen_delivery()
		load.tick(delta)
		if load.failed:
			failed=true
		if load.finished:
			delivered+=1
		if load.active.is_empty():
			owners[i]=0
	failed=failed or elapsed>=LIMIT or alive==0
	finished=not failed and delivered==CARGO_COUNT
	if failed:
		for i in range(loads.size()):
			if owners[i]!=0:
				release_owner(i)
	update_rows()

func update_rows() -> void:
	for i in range(loads.size()):
		var load: Node3D=loads[i]
		var point: Vector3=load.crate.global_position
		var kind: String=load.active.get("type","")
		rows[i]={"owner":owners[i] if not kind.is_empty() else 0,"type":kind,"index":load.index,"integrity":load.integrity,"finished":load.finished,"failed":load.failed,"length":load.length if kind=="winch" else 0.0,"pose":[point,load.crate.global_basis.get_rotation_quaternion()],"anchor":load.anchor(load.active) if kind=="winch" and load.alive(load.active) else point}

func snapshot() -> Dictionary:
	update_rows()
	return {"elapsed":elapsed,"finished":finished,"failed":failed,"rows":rows.duplicate(true),"selections":selections.duplicate(true)}

static func number_in(value: Variant, low: float, high: float) -> bool:
	return (value is int or value is float) and is_finite(float(value)) and float(value)>=low and float(value)<=high

func receive(tick_id: int,data: Dictionary) -> bool:
	if authoritative or blocked() or tick_id<=received or not number_in(data.get("elapsed"),elapsed,LIMIT) or not data.get("finished") is bool or not data.get("failed") is bool or (data["finished"] and data["failed"]):
		return false
	var incoming: Variant=data.get("rows")
	var picks: Variant=data.get("selections")
	if not incoming is Array or incoming.size()!=CARGO_COUNT or not picks is Dictionary or picks.size()!=members.size():
		return false
	var delivered:=0
	for row in incoming:
		if not row is Dictionary or not row.get("owner") is int or (row["owner"]!=0 and not members.has(row["owner"])) or row.get("type") not in ["","gripper","winch","platform"]:
			return false
		if (row["owner"]==0)!=(row["type"]=="") or not row.get("index") is int or row["index"]<0 or row["index"]>Convoy.ROUTE.size() or not row.get("finished") is bool or not row.get("failed") is bool or not number_in(row.get("integrity"),0,100):
			return false
		if row["finished"]!=(row["index"]==Convoy.ROUTE.size()) or (row["finished"] and row["owner"]!=0):
			return false
		if not number_in(row.get("length"),0,8) or (row["type"]=="winch" and row["length"]<1.5):
			return false
		var pose: Variant=row.get("pose")
		var anchor: Variant=row.get("anchor")
		if not pose is Array or pose.size()!=2 or not pose[0] is Vector3 or not pose[0].is_finite() or pose[0].length()>100000 or not pose[1] is Quaternion or not pose[1].is_finite() or absf(pose[1].length()-1.0)>0.02 or not anchor is Vector3 or not anchor.is_finite() or anchor.length()>100000:
			return false
		delivered+=int(row["finished"])
	if data["finished"] and delivered!=CARGO_COUNT:
		return false
	for id in picks:
		if not members.has(id) or not picks[id] is Dictionary:
			return false
		var pick: Dictionary=picks[id]
		if not pick.get("cargo") is int or pick["cargo"]<0 or pick["cargo"]>=CARGO_COUNT or not pick.get("tool") is int or pick["tool"]<0 or pick["tool"]>=128 or pick.get("name") not in ["-","gripper","winch","platform"]:
			return false
	received=tick_id
	elapsed=float(data["elapsed"])
	finished=data["finished"]
	failed=data["failed"]
	rows=incoming.duplicate(true)
	selections=picks.duplicate(true)
	for i in range(CARGO_COUNT):
		var q: Quaternion=rows[i]["pose"][1]
		targets[i]=Transform3D(Basis(q.normalized()),rows[i]["pose"][0])
	refresh_markers()
	return true

func interpolate(delta: float) -> void:
	if authoritative:
		return
	for i in range(CARGO_COUNT):
		crate_nodes[i].transform=crate_nodes[i].transform.interpolate_with(targets[i],1.0-exp(-15*delta))
		var cable: MeshInstance3D=cables[i]
		var point: Vector3=rows[i]["anchor"]
		var end: Vector3=crate_nodes[i].global_position
		var offset:=end-point
		cable.visible=rows[i]["type"]=="winch" and offset.length()>0.01
		if cable.visible:
			cable.global_position=(point+end)*0.5
			cable.scale.z=offset.length()
			cable.look_at(end,Vector3.RIGHT if absf(offset.normalized().dot(Vector3.UP))>0.98 else Vector3.UP)

func refresh_markers() -> void:
	for i in range(marker_sets.size()):
		var index: int=rows[i]["index"]
		for j in range(marker_sets[i].size()):
			var marker: MeshInstance3D=marker_sets[i][j]
			var state:=0 if j<index else (1 if j==index else 2)
			if marker.get_meta("freight_marker_state",-1)!=state:
				marker.material_override=Visuals.material(Color(0.23,0.39,0.30) if state==0 else (Color(0.27,0.72,0.45) if state==1 else Color(0.32,0.48,0.56)))
				marker.set_meta("freight_marker_state",state)

func summary(id: int, language: String) -> String:
	var selection: Dictionary=selections.get(id,{"cargo":0,"name":"-"})
	var index: int=selection["cargo"]
	var row: Dictionary=rows[index]
	var delivered:=0
	for entry in rows:
		delivered+=int(entry["finished"])
	var tool: String=Locale.text({"gripper":"Gripper","winch":"Winch","platform":"Platform","-":"-"}[selection["name"]],language)
	var text:=Locale.text("Cargo %d/%d | Delivered %d/%d | %.0f s",language)%[index+1,CARGO_COUNT,delivered,CARGO_COUNT,elapsed]
	text+=" | "+Locale.text("Freight %d/%d | %d%% | %s",language)%[row["index"],Convoy.ROUTE.size(),roundi(row["integrity"]),tool]
	if row["owner"]!=0:
		text+=" | "+Locale.text("Attached: own" if row["owner"]==id else "Attached: teammate",language)
	if row["type"]=="winch":
		text+=" %.1f m"%row["length"]
	return text+Locale.text(" | DELIVERED" if finished else (" | CARGO LOST" if failed else ""),language)
