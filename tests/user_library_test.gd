extends SceneTree
const Library=preload("res://scripts/persistence/user_library.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var path:="user://test_vehicle_library.json"
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	var library=Library.new()
	library.path=path
	check(library.read_library(),"empty library")
	var model=Blueprint.new()
	model.starter()
	var id:int=library.create("Мой тягач",model.encode())
	check(id==1,"named design")
	var draft=Blueprint.new()
	var draft_id:int=library.create("Draft",draft.encode())
	check(draft_id==2,"unfinished empty design")
	check(library.create(" ",model.encode())==0 and library.create("bad\nname",model.encode())==0,"invalid names")
	var invalid:Dictionary=model.encode()
	invalid["parts"][0]["kind"]="unknown"
	check(not library.update(id,invalid),"invalid update rejected")
	check(library.rename_entry(id,"Тягач 2"),"rename")
	check(library.search("ТЯГАЧ")==[id],"Unicode search")
	var duplicate:int=library.duplicate_entry(id,"Copy")
	check(duplicate==3,"duplicate")
	var detached:Dictionary=library.design_for(id)
	detached["parts"].clear()
	check(library.design_for(id)["parts"].size()==15,"copy isolated")
	var exported:String=library.export_text(id)
	var imported:int=library.import_text("Imported",exported)
	check(imported==4 and library.design_for(imported)==model.encode(),"portable JSON roundtrip")
	check(library.import_text("Bad","x".repeat(65537))==0,"oversize import")
	check(library.remove_entry(draft_id),"delete")
	var restored=Library.new()
	restored.path=path
	check(restored.read_library() and restored.entries==library.entries and restored.next_id==5,"persistent state and sequence")
	check(restored.create("New",draft.encode())==5,"IDs never reused")
	while restored.entries.size()<Library.LIMIT:
		if restored.create("Draft",draft.encode())==0:
			check(false,"fill library")
			break
	check(restored.entries.size()==Library.LIMIT and restored.create("Overflow",model.encode())==0,"bounded capacity")
	var file:=FileAccess.open(path,FileAccess.WRITE)
	file.store_string("corrupt")
	file.close()
	check(not restored.read_library() and not restored.writable,"corrupt file blocked")
	check(restored.create("No overwrite",model.encode())==0 and FileAccess.get_file_as_string(path)=="corrupt","corrupt file preserved")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	var session=load("res://scenes/main.tscn").instantiate()
	root.add_child(session)
	await process_frame
	session.user_library.path=path
	session.user_library.read_library()
	var original:Dictionary=session.model.encode()
	var custom_id:int=session.user_library.create("Draft",draft.encode())
	check(session.load_user_blueprint(custom_id) and session.model.parts.is_empty(),"load draft")
	session.undo_edit()
	check(session.model.encode()==original,"undo restores personal model")
	session.shared_editing=true
	check(not session.load_user_blueprint(custom_id),"shared isolation")
	session.shared_editing=false
	session.show_user_library()
	await process_frame
	check(is_instance_valid(session.user_library_dialog),"library UI")
	session.queue_free()
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))
	print("User library failures: ",failures)
	quit(0 if failures==0 else 1)
