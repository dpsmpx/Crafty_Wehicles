extends Node3D
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const LOCATIONS := [Vector3(-22,0,18),Vector3(0,0,38),Vector3(22,0,18)]
const RADIUS := 5.0
const HOLD := 3.0
const GOAL := 60
const COLORS := [Color(0.55,0.57,0.59),Color(0.25,0.60,0.95),Color(0.94,0.48,0.23)]
var zones: Array[Dictionary] = []
var scores: Array[int] = [0,0]
var fractions: Array[float] = [0.0,0.0]
var plates: Array[MeshInstance3D] = []
var labels: Array[Label3D] = []

func setup() -> void:
	for i in range(LOCATIONS.size()):
		zones.append({"owner":0,"challenger":0,"progress":0.0,"contested":false})
		var disk := MeshInstance3D.new()
		var cylinder := CylinderMesh.new()
		cylinder.top_radius=RADIUS
		cylinder.bottom_radius=RADIUS
		cylinder.height=0.035
		disk.mesh=cylinder
		disk.position=LOCATIONS[i]+Vector3.UP*0.08
		disk.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(disk)
		plates.append(disk)
		var label:=Label3D.new()
		label.position=LOCATIONS[i]+Vector3.UP*2.7
		label.billboard=BaseMaterial3D.BILLBOARD_ENABLED
		label.font_size=64
		add_child(label)
		labels.append(label)
	refresh()

func tick(delta: float, cars: Dictionary, entries: Dictionary) -> void:
	for i in range(zones.size()):
		var presence: Array[bool]=[false,false]
		for id in cars:
			if not entries[id]["alive"]:
				continue
			var pos: Vector3=cars[id].driver.global_position
			var distance:=Vector2(pos.x-LOCATIONS[i].x,pos.z-LOCATIONS[i].z).length()
			if distance<=RADIUS and pos.y>=-0.5 and pos.y<=3.5:
				presence[int(entries[id]["team"])-1]=true
		var zone: Dictionary=zones[i]
		zone["contested"]=presence[0] and presence[1]
		var side:=0
		if presence[0]!=presence[1]:
			side=1 if presence[0] else 2
		if zone["contested"] or side==0 or side==zone["owner"]:
			zone["challenger"]=0
			zone["progress"]=0.0
		else:
			if zone["challenger"]!=side:
				zone["challenger"]=side
				zone["progress"]=0.0
			zone["progress"]=minf(HOLD,float(zone["progress"])+delta)
			if float(zone["progress"])>=HOLD-0.00001:
				zone["owner"]=side
				zone["challenger"]=0
				zone["progress"]=0.0
		# Owned uncontested points score even after the capturer leaves.
		var owner: int=zone["owner"]
		if owner>0 and not zone["contested"] and zone["challenger"]==0:
			fractions[owner-1]+=delta
	for i in range(2):
		var whole:=floori(fractions[i]+0.000001)
		if whole>0:
			scores[i]=mini(GOAL,scores[i]+whole)
			fractions[i]=maxf(0.0,fractions[i]-whole)
	refresh()

func reached() -> bool:
	return scores[0]>=GOAL or scores[1]>=GOAL

func leading() -> int:
	return 0 if scores[0]==scores[1] else (1 if scores[0]>scores[1] else 2)

func snapshot() -> Dictionary:
	return {"scores":scores.duplicate(),"zones":zones.duplicate(true)}

func validate(data: Variant) -> bool:
	if not data is Dictionary:
		return false
	var points: Variant=data.get("scores")
	var rows: Variant=data.get("zones")
	if not points is Array or points.size()!=2 or not rows is Array or rows.size()!=LOCATIONS.size():
		return false
	for i in range(2):
		if not points[i] is int or points[i]<scores[i] or points[i]>GOAL:
			return false
	for row in rows:
		if not row is Dictionary or not row.get("owner") is int or row["owner"] not in [0,1,2] or not row.get("challenger") is int or row["challenger"] not in [0,1,2] or not row.get("contested") is bool:
			return false
		var progress: Variant=row.get("progress")
		if not (progress is int or progress is float) or not is_finite(float(progress)) or progress<0 or progress>=HOLD:
			return false
		if (row["challenger"]==0 and progress!=0) or (row["challenger"]!=0 and (row["challenger"]==row["owner"] or row["contested"])):
			return false
	return true

func receive(data: Dictionary) -> void:
	scores.assign(data["scores"])
	zones.assign(data["zones"].duplicate(true))
	refresh()

func refresh() -> void:
	for i in range(zones.size()):
		var zone: Dictionary=zones[i]
		var color: Color=COLORS[zone["owner"]]
		var plate: MeshInstance3D=plates[i]
		if not plate.has_meta("owner") or plate.get_meta("owner")!=zone["owner"]:
			plate.material_override=Visuals.material(color)
			plate.set_meta("owner",zone["owner"])
		var label: Label3D=labels[i]
		var suffix: String=" !" if zone["contested"] else (" %d%%" % roundi(float(zone["progress"])*100/HOLD) if zone["challenger"]!=0 else "")
		label.text=["A","B","C"][i]+suffix
		label.modulate=Color.WHITE if zone["contested"] else COLORS[zone["challenger"] if zone["challenger"]!=0 else zone["owner"]]
