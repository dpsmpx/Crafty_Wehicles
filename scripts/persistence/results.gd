extends RefCounted
const Missions = preload("res://scripts/domain/missions.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")
const PATH := "user://results.cfg"
var records: Dictionary = {}

func submit(id: String, elapsed: float, integrity: float) -> bool:
	return store(id,elapsed,Tracks.medal(id,elapsed,integrity))

func submit_mission(id: String, elapsed: float, integrity: float, place: int = 0) -> bool:
	return store(id,elapsed,Missions.medal(id,elapsed,integrity,place))

func store(id: String, elapsed: float, stars: int) -> bool:
	if stars == 0:
		return false
	var old: Dictionary = records.get(id, {})
	var best := minf(elapsed, float(old.get("best", INF)))
	var best_stars := maxi(stars, int(old.get("stars", 0)))
	var count := mini(int(old.get("count", 0)) + 1, 1000000)
	records[id] = {"best":best, "stars":best_stars, "count":count}
	return true

func total_stars() -> int:
	var total := 0
	for record in records.values():
		total += int(record["stars"])
	return total

func load_results(path: String = PATH) -> void:
	var cfg := ConfigFile.new()
	if cfg.load(path) != OK:
		return
	var candidate: Dictionary = {}
	var specs: Dictionary = Tracks.TRACKS.duplicate()
	specs.merge(Missions.SPECS)
	for id in specs:
		var best: Variant = cfg.get_value(id,"best",0.0)
		var stars: Variant = cfg.get_value(id,"stars",0)
		var count: Variant = cfg.get_value(id,"count",0)
		if not (best is int or best is float) or not is_finite(float(best)) or best <= 0 or best > specs[id]["limit"]:
			continue
		if not stars is int or stars < 1 or stars > 3 or not count is int or count < 1 or count > 1000000:
			continue
		candidate[id] = {"best":float(best),"stars":stars,"count":count}
	records = candidate

func save_results(path: String = PATH) -> bool:
	var cfg := ConfigFile.new()
	for id in records:
		for key in ["best","stars","count"]:
			cfg.set_value(id,key,records[id][key])
	var temp := path + ".tmp"
	if cfg.save(temp) != OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(temp), ProjectSettings.globalize_path(path)) == OK
