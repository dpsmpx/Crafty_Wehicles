extends RefCounted

const Tracks = preload("res://scripts/domain/tracks.gd")
const PATH := "user://network_results.cfg"
const MAX_COUNT := 1000000
var records: Dictionary = {}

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

func save_results(path: String = PATH) -> bool:
	var cfg := ConfigFile.new()
	for id in records:
		for key in records[id]:
			cfg.set_value(id,key,records[id][key])
	var temp := path+".tmp"
	if cfg.save(temp)!=OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(temp),ProjectSettings.globalize_path(path))==OK
