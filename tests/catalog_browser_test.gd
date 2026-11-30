extends SceneTree
const Browser=preload("res://scripts/domain/catalog_browser.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var all:=Browser.find_parts("","all",[],0,false,false)
	check(all.size()==Catalog.TYPES.size(),"every catalog part")
	var seen: Dictionary={}
	for cat in Browser.CATEGORIES:
		if cat in ["all","favorites"]:
			continue
		for id in Browser.find_parts("",cat,[],0,false,false):
			check(not seen.has(id),"exclusive category "+id)
			seen[id]=true
	check(seen.size()==all.size(),"category coverage")
	check(Browser.find_parts("electric motor","all",[],0,false,false).has("electric_motor"),"English search")
	check(Browser.find_parts("электромотор","all",[],0,false,false)==["electric_motor"],"Russian search")
	check(Browser.find_parts("","favorites",["servo"],0,false,false)==["servo"],"favorites")
	check(Browser.find_parts("","favorites",["servo"],0,true,true).is_empty(),"locked favorite excluded")
	check(Browser.normalize_favorites(["block","unknown","block",1,"servo"])==["block","servo"],"validated favorites")
	check(Browser.describe("heavy_pulse")["damage"]==Catalog.TYPES["heavy_pulse"]["damage"],"catalog stats")
	check(Browser.describe("unknown").is_empty(),"unknown stats")
	check(Browser.details("battery","ru").contains("120"),"energy stats")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.settings.career=false
	var world:Node3D=session.world
	var original:Dictionary=session.model.encode()
	check(session.select_catalog_part("servo") and session.kind=="servo","select part")
	check(session.world==world and session.model.encode()==original,"selection does not edit or rebuild world")
	session.show_part_catalog()
	await process_frame
	check(is_instance_valid(session.part_browser),"catalog opens")
	session.show_editor()
	await process_frame
	check(not is_instance_valid(session.part_browser),"dialog cleaned on mode change")
	session.settings.career=true
	check(not session.select_catalog_part("logic_timer"),"career gate")
	session.settings.career=false
	session.queue_free()
	print("Catalog browser failures: ",failures)
	quit(0 if failures==0 else 1)
