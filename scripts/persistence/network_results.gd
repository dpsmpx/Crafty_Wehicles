extends RefCounted

const Tracks = preload("res://scripts/domain/tracks.gd")
const PATH := "user://network_results.cfg"
const MAX_COUNT := 1000000
var records: Dictionary = {}
var missions: Dictionary = {}
const MISSION_MODES := ["pvp","teams","capture","coop_freight"]

static func valid_track(id: String) -> bool:
	return id in ["circuit","sprint"]

static func valid_time(value: Variant, id: String) -> bool:
	return (value is float or value is int) and is_finite(float(value)) and float(value)>0 and float(value)<=float(Tracks.TRACKS[id]["limit"])

func submit(id: String, row: Dictionary, participants: int) -> bool:
	if not valid_track(id) or participants<2 or participants>4:
		return false
	var state: Variant = row.get("state")
	var place: Variant = row.get("place")
	var time: Variant = row.get("time")
	if not place is int or state not in ["finished","dnf"]:
		return false
	if state=="finished":
		if place<1 or place>participants or not valid_time(time,id):
			return false
	elif place!=0:
		return false
	var record: Dictionary = records.get(id,{"attempts":0,"finished":0,"wins":0,"best":0.0,"place":0})
	if record["attempts"]>=MAX_COUNT:
		return false
	record["attempts"]+=1
	if state=="finished":
		record["finished"]+=1
		if place==1:
			record["wins"]+=1
		record["best"]=float(time) if record["best"]==0 else minf(record["best"],float(time))
		record["place"]=place if record["place"]==0 else mini(record["place"],place)
	records[id]=record
	return true

func load_results(path: String = PATH) -> void:
	var cfg := ConfigFile.new()
	if cfg.load(path)!=OK:
		return
	var candidate: Dictionary = {}
	for id in ["circuit","sprint"]:
		var attempts: Variant = cfg.get_value(id,"attempts",0)
		var finished: Variant = cfg.get_value(id,"finished",0)
		var wins: Variant = cfg.get_value(id,"wins",0)
		var best: Variant = cfg.get_value(id,"best",0.0)
		var place: Variant = cfg.get_value(id,"place",0)
		if not attempts is int or not finished is int or not wins is int or not place is int:
			continue
		if attempts<1 or attempts>MAX_COUNT or finished<0 or finished>attempts or wins<0 or wins>finished:
			continue
		if finished==0:
			if best!=0.0 or place!=0:
				continue
		elif not valid_time(best,id) or place<1 or place>4 or ((wins>0)!=(place==1)):
			continue
		candidate[id]={"attempts":attempts,"finished":finished,"wins":wins,"best":float(best),"place":place}
	records=candidate
	missions.clear()
	for id in MISSION_MODES:
		var entry: Dictionary = {}
		for key in ["attempts","wins","losses","draws","best","integrity"]:
			entry[key]=cfg.get_value("mission_"+id,key,0)
		if valid_mission_record(id,entry):
			missions[id]=entry

func save_results(path: String = PATH) -> bool:
	var cfg := ConfigFile.new()
	for id in records:
		for key in records[id]:
			cfg.set_value(id,key,records[id][key])
	for id in missions:
		for key in missions[id]:
			cfg.set_value("mission_"+id,key,missions[id][key])
	var temp := path+".tmp"
	if cfg.save(temp)!=OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(temp),ProjectSettings.globalize_path(path))==OK

static func number_in(value: Variant, low: float, high: float) -> bool:
	return (value is int or value is float) and is_finite(float(value)) and float(value)>=low and float(value)<=high

static func valid_mission_record(id: String, entry: Dictionary) -> bool:
	for key in ["attempts","wins","losses","draws"]:
		if not entry.get(key) is int or entry[key]<0 or entry[key]>MAX_COUNT:
			return false
	if entry["attempts"]==0 or entry["attempts"]!=entry["wins"]+entry["losses"]+entry["draws"] or (id=="coop_freight" and entry["draws"]!=0):
		return false
	if not number_in(entry.get("best"),0,360 if id=="coop_freight" else 180) or not number_in(entry.get("integrity"),0,100):
		return false
	if entry["wins"]==0 and (entry["best"]!=0 or entry["integrity"]!=0):
		return false
	return id=="coop_freight" or entry["integrity"]==0

func submit_mission(id: String, result: Dictionary) -> bool:
	if id not in MISSION_MODES:
		return false
	var outcome: Variant=result.get("outcome")
	var time: Variant=result.get("time")
	var integrity: Variant=result.get("integrity")
	if outcome not in ["win","loss","draw"] or (id=="coop_freight" and outcome=="draw") or not number_in(time,0,360 if id=="coop_freight" else 180) or not number_in(integrity,0,100) or (id!="coop_freight" and integrity!=0):
		return false
	if outcome=="win" and id=="coop_freight" and (float(time)<=0 or float(integrity)<=0):
		return false
	var record: Dictionary=missions.get(id,{"attempts":0,"wins":0,"losses":0,"draws":0,"best":0.0,"integrity":0.0})
	if record["attempts"]>=MAX_COUNT:
		return false
	record["attempts"]+=1
	record[{"win":"wins","loss":"losses","draw":"draws"}[outcome]]+=1
	if outcome=="win":
		if float(time)>0:
			record["best"]=float(time) if record["best"]==0 else minf(record["best"],float(time))
		record["integrity"]=maxf(record["integrity"],float(integrity))
	missions[id]=record
	return true
