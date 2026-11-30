extends SceneTree
const Layout=preload("res://scripts/ui/touch_layout.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var ids:=["left","right","reverse","brake","gas","fire"]
	for width in [640.0,960.0,1280.0,1600.0,2000.0]:
		for mode in Layout.PRESETS:
			for scale in [0.8,1.0,1.2]:
				var rects:=Layout.rectangles(width,ids,mode,scale,48)
				check(rects.size()==6,"six controls")
				for id in ids:
					var rect:Rect2=rects[id]
					check(rect.position.x>=0 and rect.end.x<=width and rect.size.x>0,"screen bounds")
					for other in ids:
						if other!=id:
							check(not rect.intersects(rects[other]),"nonoverlapping buttons")
	var split:=Layout.rectangles(1280,ids,"split",1,16)
	var mirror:=Layout.rectangles(1280,ids,"mirrored",1,16)
	check(split["left"].position.x<split["gas"].position.x and mirror["left"].position.x>mirror["gas"].position.x,"mirrored steering")
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.select_editor_tab("parts")
	var world:Node3D=session.world
	var preview:Node3D=session.preview
	session.change_catalog(1)
	check(session.world==world and session.preview==preview,"catalog paging retains 3D world")
	for key in ["parts","modes","tools","settings"]:
		session.select_editor_tab(key)
		for section in session.tab_rows:
			for row in session.tab_rows[section]:
				check(row.visible==(section==key),"only selected section visible")
	check(session.world==world and session.model.parts.size()==15,"tab selection preserves model")
	session.start_test()
	await process_frame
	check(session.driving and session.drive_buttons.size()==5,"driving controls")
	session.settings.touch_layout="mirrored"
	session.layout_drive_controls()
	await process_frame
	var gas:Button=session.drive_buttons["gas"]
	session.track_touch(10,gas.get_global_rect().get_center())
	check(session.active("gas"),"touch hit test")
	session.settings.touch_layout="split"
	session.layout_drive_controls()
	check(not session.active("gas"),"relayout cancels stale touches")
	session.show_editor()
	await process_frame
	check(not session.has_node("HUD/DriveControls") and session.drive_buttons.is_empty(),"drive cleanup")
	session.queue_free()
	print("Mobile layout failures: ",failures)
	quit(0 if failures==0 else 1)
