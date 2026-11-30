extends SceneTree
const Quality=preload("res://scripts/ui/quality.gd")
const Settings=preload("res://scripts/persistence/settings.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func feed(q,rate:int,seconds:int)->void:
	for i in range(rate*seconds):
		q.observe(1.0/rate)
func run_test()->void:
	var q=Quality.new()
	q.configure("auto",60,true)
	check(q.tier==1,"auto starts balanced")
	feed(q,25,5)
	check(q.tier==0,"sustained slowdown reduces quality")
	feed(q,60,8)
	check(q.tier==0,"cooldown and recovery hysteresis")
	feed(q,60,12)
	check(q.tier>=1,"sustained recovery increases quality")
	q.configure("high",60,true)
	feed(q,20,10)
	check(q.tier==2,"manual mode unchanged")
	q.configure("auto",30,true)
	feed(q,30,12)
	check(q.tier==2,"30 FPS target can recover")
	q.observe(2.0)
	check(q.tier==2 and q.measured_fps==0,"suspension resets sampling")
	q.configure("low",60,true)
	var light:=DirectionalLight3D.new()
	root.add_child(light)
	q.apply(root,light)
	check(not light.shadow_enabled and is_equal_approx(root.scaling_3d_scale,0.70) and root.msaa_3d==Viewport.MSAA_DISABLED,"low settings applied")
	q.configure("high",60,false)
	q.apply(root,light)
	check(not light.shadow_enabled and is_equal_approx(root.scaling_3d_scale,1.0) and root.msaa_3d==Viewport.MSAA_2X,"manual shadow preference respected")
	check(Engine.physics_ticks_per_second==60,"unchanged simulation frequency")
	var data:Dictionary=q.report()
	check(data.has("draw_calls") and data.has("physics_ms"),"performance metrics")
	var settings=Settings.new()
	var path:="user://test_quality_invalid.cfg"
	var cfg:=ConfigFile.new()
	cfg.set_value("graphics","profile","invalid")
	cfg.set_value("graphics","performance_hud","invalid")
	cfg.save(path)
	settings.load_settings(path)
	check(settings.graphics_profile=="high" and not settings.performance_hud,"invalid values ignored")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	light.queue_free()
	print("Quality failures: ",failures)
	quit(0 if failures==0 else 1)
