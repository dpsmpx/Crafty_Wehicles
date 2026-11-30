extends Node3D
const CapturePoints = preload("res://scripts/network/capture_points.gd")
var capture: Node3D
const Weapons = preload("res://scripts/simulation/weapons.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const GameAudio = preload("res://scripts/audio/game_audio.gd")
const LIMIT := 180.0
const MAX_EVENTS := 32
var authoritative := false
var teams := false
var entries: Dictionary = {}
var weapons: Node3D
var countdown := 3.0
var elapsed := 0.0
var ended := false
var winner := 0
var winning_team := 0
var revision := 0
var received := -1
var shot_events: Array = []
var turret_ids: Dictionary = {}
var last_shot_tick := -1

func setup(roster: Dictionary, cars: Dictionary, host: bool, team_mode: bool, capture_mode: bool = false) -> void:
	authoritative=host
	teams=team_mode
	if capture_mode:
		capture=CapturePoints.new()
		add_child(capture)
		capture.setup()
	weapons=Weapons.new()
	add_child(weapons)
	if host:
		weapons.shot_trace.connect(collect_shot)
	var ids: Array=roster.keys()
	ids.sort()
	for i in range(ids.size()):
		var id: int=ids[i]
		var turrets: Dictionary={}
		for part in roster[id]["design"]["parts"]:
			if part["kind"]=="turret":
				turrets[int(part["id"])]=true
		turret_ids[id]=turrets
		entries[id]={"name":roster[id]["name"],"team":i%2+1 if teams else 0,"alive":true,"ammo":0,"reserve":0,"turrets":{},"group":0,"heat":0.0,"overheated":false,"power_blocked":false,"group_ammo":0,"group_reserve":0}
		if host:
			weapons.register_assembly(cars[id])
			for body in cars[id].bodies:
				body.freeze=true
			refresh_ammo(id,cars[id])

func blocked(id: int) -> bool:
	return countdown>0 or ended or not entries.get(id,{}).get("alive",false)

func refresh_ammo(id: int, car: Node3D) -> void:
	var loaded:=0
	var reserve:=0
	var angles: Dictionary={}
	for state in weapons.states.values():
		var body: VehicleBody3D=state["body"]
		if car.bodies.has(body) and body.get_meta("runtime_parts",{}).has(state["id"]):
			loaded+=int(state["magazine"])
			reserve+=int(state["reserve"])
			if state["kind"]=="turret":
				angles[state["id"]]=wrapf(float(state["angle"]),-PI,PI)
	entries[id]["ammo"]=loaded
	entries[id]["reserve"]=reserve
	entries[id]["turrets"]=angles
	var info: Dictionary=weapons.group_status(car,entries[id]["group"])
	for key in ["heat","overheated","power_blocked"]:
		entries[id][key]=info[key]
	entries[id]["group_ammo"]=info["ammo"]
	entries[id]["group_reserve"]=info["reserve"]

func collect_shot(start: Vector3, finish: Vector3) -> void:
	if shot_events.size()<MAX_EVENTS:
		shot_events.append([start,finish])

func take_events() -> Array:
	var result:=shot_events.duplicate()
	shot_events.clear()
	return result

func opponents_for(id: int, cars: Dictionary) -> Array:
	var result: Array=[]
	for peer in cars:
		if peer!=id and (not teams or entries[id]["team"]!=entries[peer]["team"]):
			result.append(cars[peer])
	return result

func aim_for(id: int, cars: Dictionary) -> Vector3:
	var body: VehicleBody3D=cars[id].driver
	var target:=body.global_position+body.global_basis.z*40.0
	var nearest:=INF
	for peer in cars:
		if peer==id or not entries[peer]["alive"] or (teams and entries[peer]["team"]==entries[id]["team"]):
			continue
		var point: Vector3=cars[peer].driver.to_global(Vector3(0,1,0))
		var distance:=body.global_position.distance_squared_to(point)
		if distance<nearest:
			nearest=distance
			target=point
	return target

func tick(delta: float, cars: Dictionary, commands: Dictionary, now: int) -> void:
	weapons.advance(delta)
	if not authoritative or ended:
		return
	if countdown>0:
		countdown=maxf(0,countdown-delta)
		if countdown<=0.00001:
			countdown=0
			for car in cars.values():
				for body in car.bodies:
					body.freeze=false
		revision+=1
		return
	elapsed=minf(LIMIT,elapsed+delta)
	for id in entries:
		if entries[id]["alive"] and (not cars.has(id) or cars[id].combat_disabled() or cars[id].driver.global_position.y < -10):
			entries[id]["alive"]=false
	var living: Array=[]
	var remaining_teams: Dictionary={}
	for id in entries:
		if entries[id]["alive"]:
			living.append(id)
			remaining_teams[entries[id]["team"]]=true
	if is_instance_valid(capture):
		capture.tick(delta,cars,entries)
	var capture_done: bool=is_instance_valid(capture) and capture.reached()
	if (teams and remaining_teams.size()<=1) or (not teams and living.size()<=1) or elapsed>=LIMIT or capture_done:
		ended=true
		if teams and remaining_teams.size()==1:
			winning_team=remaining_teams.keys()[0]
		elif not teams and living.size()==1:
			winner=living[0]
		elif is_instance_valid(capture) and remaining_teams.size()==2:
			winning_team=capture.leading()
		revision+=1
		return
	for id in cars:
		if not entries[id]["alive"]:
			continue
		var command: Dictionary=commands[id]
		var trigger: bool=command.get("fire",false) and now-int(command["time"])<=600
		weapons.fire_assembly(cars[id],opponents_for(id,cars),[],aim_for(id,cars),delta,trigger,entries[id]["group"])
		refresh_ammo(id,cars[id])
	revision+=1

func reload(id: int,cars: Dictionary) -> bool:
	if not authoritative or blocked(id) or not cars.has(id):
		return false
	weapons.reload_all(cars[id],entries[id]["group"])
	return true

func disconnect_player(id: int,cars: Dictionary) -> void:
	if authoritative and entries.has(id):
		entries[id]["alive"]=false
		if cars.has(id):
			for key in weapons.states.keys():
				if cars[id].bodies.has(weapons.states[key]["body"]):
					weapons.states.erase(key)
		revision+=1

func snapshot() -> Dictionary:
	return {"revision":revision,"countdown":countdown,"elapsed":elapsed,"ended":ended,"winner":winner,"winning_team":winning_team,"entries":entries.duplicate(true),"capture":capture.snapshot() if is_instance_valid(capture) else {}}

static func number_in(value: Variant, low: float, high: float) -> bool:
	return (value is int or value is float) and is_finite(float(value)) and float(value)>=low and float(value)<=high

func receive(data: Dictionary, visuals: Dictionary) -> bool:
	if authoritative or ended or not data.get("revision") is int or data["revision"]<=received or not data.get("ended") is bool:
		return false
	var rows: Variant=data.get("entries")
	var next_winner: Variant=data.get("winner")
	var next_team: Variant=data.get("winning_team")
	if not rows is Dictionary or rows.size()!=entries.size() or not next_winner is int or not next_team is int or not number_in(data.get("countdown"),0,countdown) or not number_in(data.get("elapsed"),elapsed,LIMIT):
		return false
	if is_instance_valid(capture):
		if not capture.validate(data.get("capture")):
			return false
	elif data.get("capture")!={}:
		return false
	if next_winner!=0 and (teams or not entries.has(next_winner)) or next_team!=0 and (not teams or next_team not in [1,2]):
		return false
	if not data["ended"] and (next_winner!=0 or next_team!=0):
		return false
	for id in rows:
		if not entries.has(id) or not rows[id] is Dictionary:
			return false
		var row: Dictionary=rows[id]
		if row.get("name")!=entries[id]["name"] or row.get("team")!=entries[id]["team"] or not row.get("alive") is bool or (not entries[id]["alive"] and row["alive"]):
			return false
		if not row.get("ammo") is int or row["ammo"]<0 or row["ammo"]>2304 or not row.get("reserve") is int or row["reserve"]<0 or row["reserve"]>9216:
			return false
		if not row.get("group") is int or row["group"]<0 or row["group"]>4 or not number_in(row.get("heat"),0,1) or not row.get("overheated") is bool or not row.get("power_blocked") is bool:
			return false
		if not row.get("group_ammo") is int or row["group_ammo"]<0 or row["group_ammo"]>row["ammo"] or not row.get("group_reserve") is int or row["group_reserve"]<0 or row["group_reserve"]>row["reserve"]:
			return false
		var angles: Variant=row.get("turrets")
		if not angles is Dictionary or angles.size()>128:
			return false
		for part in angles:
			if not turret_ids[id].has(part) or not number_in(angles[part],-PI-0.001,PI+0.001):
				return false
	if next_winner!=0 and not rows[next_winner]["alive"]:
		return false
	if next_team!=0:
		var team_alive:=false
		for row in rows.values():
			team_alive=team_alive or (row["alive"] and row["team"]==next_team)
		if not team_alive:
			return false
	received=data["revision"]
	countdown=float(data["countdown"])
	elapsed=float(data["elapsed"])
	ended=data["ended"]
	winner=next_winner
	winning_team=next_team
	entries=rows.duplicate(true)
	if is_instance_valid(capture):
		capture.receive(data["capture"])
	for id in visuals:
		for part in entries[id]["turrets"]:
			if visuals[id].has(part) and visuals[id][part].has_node("TurretHead"):
				visuals[id][part].get_node("TurretHead").rotation.y=entries[id]["turrets"][part]
	return true

func receive_events(tick_id: int, events: Array) -> bool:
	if authoritative or tick_id<=last_shot_tick or events.size()>MAX_EVENTS:
		return false
	for row in events:
		if not row is Array or row.size()!=2 or not row[0] is Vector3 or not row[1] is Vector3 or not row[0].is_finite() or not row[1].is_finite() or row[0].length()>100000 or row[1].length()>100000 or row[0].distance_to(row[1])>60:
			return false
	last_shot_tick=tick_id
	for row in events:
		weapons.trace(row[0],row[1])
		GameAudio.emit_at(self,"shot",row[0],0.65)
	return true

func summary(id: int, language: String) -> String:
	if countdown>0:
		return Locale.text("Start in %d",language)%ceili(countdown)
	var own: Dictionary=entries.get(id,{})
	var living:=0
	for entry in entries.values():
		living+=int(entry["alive"])
	var result:=Locale.text("Alive %d/%d | Ammo %d / %d | %.0f s",language)%[living,entries.size(),own.get("ammo",0),own.get("reserve",0),maxf(0,LIMIT-elapsed)]
	result+=" | "+Locale.text("Weapon group %s | %d/%d | Heat %d%%",language)%[Locale.text("All weapons",language) if own.get("group",0)==0 else str(own["group"]),own.get("group_ammo",0),own.get("group_reserve",0),roundi(float(own.get("heat",0))*100)]
	if own.get("overheated",false):
		result+=" | "+Locale.text("Cooling",language)
	if own.get("power_blocked",false):
		result+=" | "+Locale.text("No weapon power",language)
	if teams:
		result+=" | "+Locale.text("Team %d",language)%own.get("team",0)
	if is_instance_valid(capture):
		result+=" | "+Locale.text("Points %d : %d / %d",language)%[capture.scores[0],capture.scores[1],CapturePoints.GOAL]
	if ended:
		var draw:=winner==0 and winning_team==0
		var won: bool =winner==id or (teams and winning_team==own.get("team",0))
		result+=" | "+Locale.text("Draw" if draw else ("Victory" if won else "Defeat"),language)
	elif not own.get("alive",false):
		result+=" | "+Locale.text("Eliminated",language)
	return result

func cycle_group(id: int,cars: Dictionary) -> bool:
	if not authoritative or blocked(id) or not cars.has(id):
		return false
	entries[id]["group"]=(int(entries[id]["group"])+1)%5
	refresh_ammo(id,cars[id])
	revision+=1
	return true
