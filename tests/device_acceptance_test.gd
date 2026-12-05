extends SceneTree
const Recovery=preload("res://scripts/persistence/recovery.gd")
const Report=preload("res://scripts/ui/device_report.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var path:="user://test_editor_recovery.json"
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	var r=Recovery.new()
	r.path=path
	var model=Blueprint.new()
	model.starter()
	r.changed()
	check(r.tick(4.0,model) and not FileAccess.file_exists(path),"debounced write")
	check(r.tick(1.0,model) and FileAccess.file_exists(path),"draft saved")
	var other=Recovery.new()
	other.path=path
	check(other.inspect(),"pending recovery")
	var draft=Blueprint.new()
	other.changed()
	check(other.flush(draft),"pending guard")
	check(other.restore(draft) and draft.encode()==model.encode(),"restore original")
	draft.clear()
	other.changed()
	check(other.flush(draft),"flush on pause")
	var restored=Recovery.new()
	restored.path=path
	check(restored.inspect() and restored.restore(model) and model.parts.is_empty(),"empty draft valid")
	check(restored.discard() and not FileAccess.file_exists(path),"explicit discard")
	var report=Report.new()
	report.start({"version":"test","mode":"editor"})
	var metrics={"physics_ms":2.0,"process_ms":3.0,"draw_calls":12,"objects":30,"memory_bytes":10000}
	for i in range(600):
		report.observe(1.0/60,metrics)
	check(report.active and not report.complete,"not premature")
	for i in range(610):
		report.observe(1.0/60,metrics)
	check(report.complete and report.text().contains("mean FPS: 60.00") and report.draws_peak==12,"20-second aggregate")
	report.start({})
	report.observe(1.0,metrics)
	check(not report.active and not report.complete,"suspension cancels")
	var scene=load("res://scenes/main.tscn").instantiate()
	root.add_child(scene)
	await process_frame
	var info:Dictionary=scene.diagnostic_context()
	var project_version:=str(ProjectSettings.get_setting("application/config/version",""))
	var preset:=ConfigFile.new()
	check(preset.load("res://export_presets.cfg")==OK,"Android preset readable")
	check(not project_version.is_empty() and info["version"]==project_version and str(preset.get_value("preset.0.options","version/name",""))==project_version and int(preset.get_value("preset.0.options","version/code",0))>0,"build identity")
	check(info["physics_hz"]==120,"default physics rate")
	scene.show_device_report()
	await process_frame
	scene.queue_free()
	print("Device acceptance failures: ",failures)
	quit(0 if failures==0 else 1)
