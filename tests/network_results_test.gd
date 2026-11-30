extends SceneTree
const Records = preload("res://scripts/persistence/network_results.gd")
var failures := 0
func check(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize() -> void:
	call_deferred("run_test")
func run_test() -> void:
	var r = Records.new()
	check(r.submit("sprint",{"state":"finished","place":2,"time":30.0},3),"finish")
	check(r.submit("sprint",{"state":"finished","place":1,"time":35.0},2),"win")
	check(r.submit("sprint",{"state":"dnf","place":0,"time":9.0},4),"DNF")
	check(not r.submit("sprint",{"state":"racing","place":1,"time":10.0},2),"unfinished rejected")
	check(not r.submit("sprint",{"state":"finished","place":3,"time":10.0},2),"impossible place rejected")
	check(not r.submit("sprint",{"state":"finished","place":1,"time":INF},2),"invalid time rejected")
	check(r.records["sprint"]=={"attempts":3,"finished":2,"wins":1,"best":30.0,"place":1},"independent bests and counts")
	check(r.submit_mission("pvp",{"outcome":"win","time":42.0,"integrity":0.0}),"battle win")
	check(r.submit_mission("pvp",{"outcome":"draw","time":180.0,"integrity":0.0}),"battle draw")
	check(r.submit_mission("coop_freight",{"outcome":"win","time":110.0,"integrity":92.0}),"freight success")
	check(r.submit_mission("coop_freight",{"outcome":"win","time":100.0,"integrity":80.0}),"independent bests")
	check(not r.submit_mission("coop_freight",{"outcome":"draw","time":100.0,"integrity":80.0}),"invalid freight draw")
	check(r.missions["coop_freight"]["best"]==100.0 and r.missions["coop_freight"]["integrity"]==92.0,"freight bests")
	var path := "user://test_network_results.cfg"
	check(r.save_results(path),"save")
	var loaded = Records.new()
	loaded.load_results(path)
	check(loaded.records==r.records and loaded.missions==r.missions,"roundtrip")
	var cfg := ConfigFile.new()
	cfg.set_value("circuit","attempts",2)
	cfg.set_value("circuit","finished",1)
	cfg.set_value("circuit","wins",2)
	cfg.save(path)
	loaded.load_results(path)
	check(loaded.records.is_empty(),"corrupt record rejected")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("Network records failures: ",failures)
	quit(0 if failures==0 else 1)
