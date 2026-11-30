extends Node3D
const Tracks = preload("res://scripts/domain/tracks.gd")
const TrackRun = preload("res://scripts/simulation/track_run.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const START_DELAY := 3.0
var track := "circuit"
var spec: Dictionary = {}
var authoritative := false
var local_id := 1
var countdown := START_DELAY
var elapsed := 0.0
var ended := false
var runs: Dictionary = {}
var names: Dictionary = {}
var entries: Dictionary = {}
var finish_order: Array[int] = []
var markers: Node3D
var revision := 0
var received := -1

func setup(id: String, roster: Dictionary, host: bool, own_id: int) -> void:
	track = id
	spec = Tracks.TRACKS[id]
	authoritative = host
	local_id = own_id
	for peer in roster:
		names[peer] = roster[peer]["name"]
		entries[peer] = {"index":0,"time":0.0,"state":"racing","place":0}
		if host:
			var run := TrackRun.new()
			add_child(run)
			run.setup(track,false)
			runs[peer] = run
	markers = TrackRun.new()
	add_child(markers)
	markers.setup(track,true)

func blocked(id: int) -> bool:
	return countdown>0 or ended or entries.get(id,{}).get("state")!="racing"

func disconnect_player(id: int) -> void:
	if authoritative and entries.has(id) and entries[id]["state"]=="racing":
		entries[id]["state"]="dnf"
		runs[id].failed=true
		revision += 1

func progress(id: int, cars: Dictionary) -> float:
	var entry: Dictionary = entries[id]
	if entry["state"]=="finished":
		return 1000.0-float(entry["place"])
	if entry["state"]=="dnf" or not cars.has(id):
		return -1.0
	var index: int = entry["index"]
	var start: Vector3 = Vector3.ZERO if index==0 else spec["points"][index-1]
	var goal: Vector3 = spec["points"][index]
	var segment := goal-start
	var pos: Vector3 = cars[id].driver.global_position
	pos.y=0
	return float(index)+clampf((pos-start).dot(segment)/maxf(segment.length_squared(),0.01),0,0.999)

func tick(delta: float, cars: Dictionary) -> void:
	if not authoritative or ended:
		return
	if countdown>0:
		countdown=maxf(0,countdown-delta)
		if countdown==0:
			for id in cars:
				for body in cars[id].bodies:
					body.freeze=false
				runs[id].started=true
		revision+=1
		return
	elapsed+=delta
	var ids: Array = cars.keys()
	ids.sort()
	for id in ids:
		if entries[id]["state"]!="racing":
			continue
		var car: Node3D = cars[id]
		var run: Node3D = runs[id]
		run.tick(delta,car.driver,car.damage.total_ratio(),car.combat_disabled())
		var entry: Dictionary = entries[id]
		entry["index"]=run.index
		entry["time"]=run.elapsed
		if run.finished:
			finish_order.append(id)
			entry["state"]="finished"
			entry["place"]=finish_order.size()
		elif run.failed:
			entry["state"]="dnf"
	var ordered: Array = entries.keys()
	ordered.sort_custom(func(a,b):
		var pa := progress(a,cars)
		var pb := progress(b,cars)
		return int(a)<int(b) if is_equal_approx(pa,pb) else pa>pb
	)
	var active := false
	for i in range(ordered.size()):
		var entry: Dictionary = entries[ordered[i]]
		if entry["state"]=="racing":
			entry["place"]=i+1
			active=true
		elif entry["state"]=="dnf":
			entry["place"]=0
	ended=not active
	revision+=1
	update_markers()

func snapshot() -> Dictionary:
	return {"revision":revision,"countdown":countdown,"elapsed":elapsed,"ended":ended,"entries":entries.duplicate(true)}

func receive(data: Dictionary) -> bool:
	if authoritative or ended or not data.get("revision") is int or int(data["revision"])<=received or not data.get("ended") is bool:
		return false
	var clock: Variant = data.get("elapsed")
	var start: Variant = data.get("countdown")
	var rows: Variant = data.get("entries")
	if not number_in(clock,0,float(spec["limit"])+1) or not number_in(start,0,START_DELAY) or not rows is Dictionary or rows.size()!=names.size():
		return false
	var places: Dictionary = {}
	var active := false
	if float(clock)<elapsed or float(start)>countdown:
		return false
	for id in rows:
		if not names.has(id) or not rows[id] is Dictionary:
			return false
		var entry: Dictionary = rows[id]
		var index: Variant = entry.get("index")
		var place: Variant = entry.get("place")
		var state: Variant = entry.get("state")
		if not index is int or index<0 or index>spec["points"].size() or not place is int or place<0 or place>names.size() or state not in ["racing","finished","dnf"] or not number_in(entry.get("time"),0,float(spec["limit"])+1):
			return false
		if (state=="finished" and (place==0 or index!=spec["points"].size())) or (state=="racing" and index==spec["points"].size()) or (state=="dnf" and place!=0) or (data["ended"] and state=="racing"):
			return false
		var prior: Dictionary = entries[id]
		if index<int(prior["index"]) or (prior["state"]!="racing" and state!=prior["state"]):
			return false
		if state=="finished" and (float(entry["time"])<=0 or float(entry["time"])>float(clock)+0.01):
			return false
		active = active or state=="racing"
		if place>0:
			if places.has(place):
				return false
			places[place]=true
	if data["ended"]==active:
		return false
	received=data["revision"]
	countdown=float(start)
	elapsed=float(clock)
	ended=data["ended"]
	entries=rows.duplicate(true)
	update_markers()
	return true

static func number_in(value: Variant, low: float, high: float) -> bool:
	return (value is int or value is float) and is_finite(float(value)) and float(value)>=low and float(value)<=high

func update_markers() -> void:
	var index: int = entries.get(local_id,{}).get("index",0)
	if not is_instance_valid(markers) or markers.index==index:
		return
	markers.index=index
	for i in range(markers.markers.size()):
		var plate: MeshInstance3D = markers.markers[i].get_child(0)
		plate.material_override=Visuals.material(Color(0.24,0.74,0.46) if i==index else (Color(0.19,0.34,0.25) if i<index else Color(0.31,0.42,0.57)))

func summary(language: String) -> String:
	if countdown>0:
		return Locale.text("Start in %d",language)%ceili(countdown)
	var own: Dictionary = entries.get(local_id,{})
	return Locale.text("Place %d/%d | Gates %d/%d | %.1f s",language)%[own.get("place",0),names.size(),own.get("index",0),spec["points"].size(),elapsed]+(" | "+Locale.text("Race ended",language) if ended else "")

func standings(language: String) -> String:
	var lines: PackedStringArray=[]
	var ids: Array=entries.keys()
	ids.sort_custom(func(a,b):
		var pa: int=entries[a]["place"]
		var pb: int=entries[b]["place"]
		return int(a)<int(b) if pa==pb else (pb==0 or (pa>0 and pa<pb))
	)
	for id in ids:
		var row: Dictionary=entries[id]
		var rank: String="—" if row["place"]==0 else str(row["place"])
		var result: String=Locale.text("DNF",language) if row["state"]=="dnf" else ("%.1f s"%row["time"] if row["state"]=="finished" else "%d/%d"%[row["index"],spec["points"].size()])
		lines.append("%s. %s — %s"%[rank,names[id],result])
	return "\n".join(lines)
