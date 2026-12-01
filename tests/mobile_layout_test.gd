extends SceneTree
const Layout=preload("res://scripts/ui/touch_layout.gd")
const DriveInput=preload("res://scripts/ui/drive_input.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var mixer=DriveInput.new()
	var zero:=DriveInput.mix({},{"steer":0.1,"gas":0.05},0.16,0.1,false)
	check(zero["throttle"]==0 and zero["steer"]==0 and not zero["pressed"],"dead zone removes drift")
	var analog:=DriveInput.mix({},{"steer":0.58,"gas":0.55},0.16,0.1,false)
	check(is_equal_approx(analog["steer"],-0.5) and is_equal_approx(analog["throttle"],0.5),"rescale remaining axis range")
	var inverse:=DriveInput.mix({},{"steer":-1.0,"reverse":1.0},0.16,0.1,true)
	check(inverse["steer"]==-1.0 and inverse["throttle"]==-1.0,"inversion and full reverse")
	var digital:=DriveInput.mix({"left":true,"right":true,"gas":true}, {"steer":1.0,"reverse":1.0},0.16,0.1,false)
	check(digital["steer"]==0 and digital["throttle"]==1.0 and digital["pressed"],"digital priority and opposing controls")
	var brake:=DriveInput.mix({"brake":true,"gas":true},{"fire":true},0.16,0.1,false)
	check(brake["throttle"]==0 and brake["brake"] and brake["fire"],"braking overrides traction")
	var invalid:=DriveInput.mix({},{"steer":NAN,"gas":INF,"reverse":-1.0},0.16,0.1,false)
	check(not invalid["pressed"] and invalid["throttle"]==0 and invalid["steer"]==0,"nonfinite and out-of-range axes")
	check(mixer.gate(digital,false)["brake"] and mixer.awaiting_release,"background neutral brake")
	check(mixer.gate(digital,true)["throttle"]==0 and mixer.awaiting_release,"held inputs blocked on resume")
	check(mixer.gate(zero,true)["brake"] and not mixer.awaiting_release,"neutral rearm")
	check(mixer.gate(digital,true)["throttle"]==1.0,"new command accepted")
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
	session.drive_focused=true
	session.drive_paused=false
	var drag:=InputEventScreenDrag.new()
	drag.index=41
	drag.position=gas.get_global_rect().get_center()
	session._input(drag)
	check(not session.active("gas"),"drag without a fresh control touch is ignored")
	var press:=InputEventScreenTouch.new()
	press.index=41
	press.pressed=true
	press.position=drag.position
	session._input(press)
	check(session.active("gas") and session.touch_contacts.has(41),"fresh touch accepted")
	session._notification(Node.NOTIFICATION_APPLICATION_FOCUS_OUT)
	check(not session.active("gas") and session.touch_contacts.is_empty() and not session.drive_controls_permitted(),"focus loss clears touch and suppresses input")
	session._notification(Node.NOTIFICATION_APPLICATION_PAUSED)
	session._notification(Node.NOTIFICATION_APPLICATION_FOCUS_IN)
	check(not session.drive_controls_permitted(),"focus alone cannot resume paused input")
	session._notification(Node.NOTIFICATION_APPLICATION_RESUMED)
	check(session.drive_controls_permitted(),"focus and resume both required")
	session._input(drag)
	check(not session.active("gas"),"old drag cannot reactivate after resume")
	session.show_gamepad_settings()
	check(not session.drive_controls_permitted(),"gamepad dialog blocks commands")
	session.show_editor()
	await process_frame
	check(not session.has_node("HUD/DriveControls") and session.drive_buttons.is_empty(),"drive cleanup")
	session.queue_free()
	print("Mobile layout failures: ",failures)
	quit(0 if failures==0 else 1)
