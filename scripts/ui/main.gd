extends Node3D

var weapon_group:=0
const Browser=preload("res://scripts/domain/catalog_browser.gd")
var part_browser: AcceptDialog
const Paint=preload("res://scripts/domain/paint.gd")
const Recovery=preload("res://scripts/persistence/recovery.gd")
const DeviceReport=preload("res://scripts/ui/device_report.gd")
const PerformanceTrace=preload("res://scripts/ui/performance_trace.gd")
const NativePoseBridge=preload("res://scripts/ui/native_pose_bridge.gd")
var native_pose_bridge=NativePoseBridge.new()
var native_preview_pending:=false
var native_preview_size:=Vector2i.ZERO
var native_preview_dialog:AcceptDialog
const NativeGpuTexture=preload("res://scripts/ui/native_gpu_texture.gd")
var native_preview_owner:Object
var native_preview_shared:=false
var native_preview_texture:TextureRect
var native_stream_owner:Object
var native_stream_layer:CanvasLayer
var native_stream_size:=Vector2i.ZERO
var native_stream_elapsed:=0.0
var native_stream_last_stats:=PackedInt64Array()
const NativeRenderGate=preload("res://scripts/ui/native_render_gate.gd")
var native_render_gate=NativeRenderGate.new()
const NativeABBA=preload("res://scripts/ui/native_abba.gd")
var native_abba=NativeABBA.new()
var abba_ticks:=0
var abba_anchor:=Vector3.ZERO
var abba_body_id:=0
var abba_window:=Vector2i.ZERO
var abba_context_key:=""
var abba_anchor_locked:=false
var trace=PerformanceTrace.new()
var recovery=Recovery.new()
var device_report=DeviceReport.new()
var report_notice: Label
var report_context_key := ""
const UserLibrary=preload("res://scripts/persistence/user_library.gd")
var user_library = UserLibrary.new()
var user_library_dialog: AcceptDialog
const Templates=preload("res://scripts/domain/templates.gd")
const TouchLayout = preload("res://scripts/ui/touch_layout.gd")
const DriveInput = preload("res://scripts/ui/drive_input.gd")
var drive_input=DriveInput.new()
var drive_pad_id: int=-1
var drive_focused:=true
var drive_paused:=false
var gamepad_dialog_open:=false
var touch_contacts: Dictionary={}
var editor_tab := "parts"
var tab_rows: Dictionary = {}
var tab_buttons: Dictionary = {}
var catalog_bar: HBoxContainer
var drive_control_root: Control
const Quality = preload("res://scripts/ui/quality.gd")
var quality = Quality.new()
var performance_label: Label
var fps_label: Label
var fps_elapsed:=0.0
var performance_elapsed := 0.0
var local_hud_elapsed := 0.0
const NetworkResults = preload("res://scripts/persistence/network_results.gd")
const NetworkRoom = preload("res://scripts/network/room.gd")
const NetworkProtocol = preload("res://scripts/network/protocol.gd")
const Tutorial = preload("res://scripts/domain/tutorial.gd")
const GameAudio = preload("res://scripts/audio/game_audio.gd")
const Race = preload("res://scripts/simulation/race.gd")
const Missions = preload("res://scripts/domain/missions.gd")
const Career = preload("res://scripts/domain/career.gd")
const Surface = preload("res://scripts/simulation/surface.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")
const TrackWorld = preload("res://scripts/simulation/track_world.gd")
const TrackRun = preload("res://scripts/simulation/track_run.gd")
const Results = preload("res://scripts/persistence/results.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Convoy = preload("res://scripts/simulation/convoy.gd")
const Logistics = preload("res://scripts/simulation/logistics.gd")
const Battle = preload("res://scripts/simulation/battle.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const LogicBoard = preload("res://scripts/domain/logic_board.gd")
const LogicConfig = preload("res://scripts/domain/logic_config.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Store = preload("res://scripts/persistence/blueprint_store.gd")
const PartBatch = preload("res://scripts/ui/part_batch.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")

const Challenge = preload("res://scripts/simulation/challenge.gd")

const History = preload("res://scripts/domain/edit_history.gd")
const Commands = preload("res://scripts/domain/build_commands.gd")

const Settings = preload("res://scripts/persistence/settings.gd")
const Locale = preload("res://scripts/ui/locale.gd")
const Clipboard = preload("res://scripts/domain/group_clipboard.gd")
var settings = Settings.new()
var network: Node
var network_results = NetworkResults.new()
var network_status: Label
var network_players: OptionButton
var lan_rooms: OptionButton
var lan_status: Label
var network_dialog: AcceptDialog
var network_driving := false
var network_hud_elapsed := 0.0
var shared_editing := false
var shared_workspace: Dictionary = {}
var shared_seen := -1
const SHARED_COPY := "user://shared_blueprint.json"
var tutorial = Tutorial.new()
var tutorial_backup: Dictionary = {}
var tutorial_hint: Label
var audio: Node3D
var audio_progress := -1
var audio_outcome := ""
var clipboard = Clipboard.new()
var group_anchor := Vector3i.ZERO
var group_active := false
var extras_open := false
var catalog_page := 0
var manual_channel := 1
const PAGE_SIZE := 6
var model = Blueprint.new()
var history = History.new()
var symmetry := false
var slot := 0
var light_node: DirectionalLight3D
var ghost: Node3D
var ghost_key := ""
var mirror_cursor: MeshInstance3D
var pitch := 0.60
var editor_touches: Dictionary = {}
var editor_origins: Dictionary = {}
var gesture_used := false
var selected_mode := "sandbox"
var selected_track := "circuit"
var track_run: Node3D
var race: Node3D
var mission_recorded := false
var results = Results.new()
var career_results = Results.new()
var challenge: Node3D
var world: Node3D
var preview: Node3D
var cursor_node: MeshInstance3D
var camera: Camera3D
var vehicle: VehicleBody3D
var assembly: Node3D
var battle: Node3D
var logistics: Node3D
var panel: VBoxContainer
var status: Label
var telemetry: Label
var cursor := Vector3i.ZERO
var kind := "block"
var yaw := 0
var orbit := 0.6
var zoom := 13.0
var driving := false
var held: Dictionary = {}
var touches: Dictionary = {}
var drive_buttons: Dictionary = {}

func _ready() -> void:
	settings.load_settings()
	Engine.physics_ticks_per_second=settings.physics_hz
	network = NetworkRoom.new()
	network.name = "NetworkRoom"
	add_child(network)
	network.changed.connect(refresh_network_dialog)
	network.discovery_changed.connect(refresh_lan_dialog)
	network.drive_changed.connect(network_drive_changed,CONNECT_DEFERRED)
	network.build_changed.connect(shared_build_changed,CONNECT_DEFERRED)
	network.race_completed.connect(record_network_result)
	network.mission_completed.connect(record_network_mission)
	network_results.load_results()
	tutorial.load_progress()
	results.load_results()
	career_results.load_results(Career.PATH)
	slot = settings.slot
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.58, 0.75, 0.86)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.85, 0.91, 1.0)
	env.environment.ambient_light_energy = 0.75
	add_child(env)
	var light := DirectionalLight3D.new()
	light_node = light
	light.rotation_degrees = Vector3(-48, -35, 0)
	light.light_energy = 1.15
	light.shadow_enabled = settings.shadows
	add_child(light)
	camera = Camera3D.new()
	camera.fov = 65
	add_child(camera)
	camera.current = true
	audio = GameAudio.new()
	add_child(audio)
	audio.configure(settings)
	model.starter()
	if OS.has_feature("mobile"):
		recovery.inspect()
	Engine.max_fps = settings.fps
	configure_quality()
	show_editor()
	create_performance_hud()
	if DisplayServer.get_name()!="headless":
		RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(),true)
	trace.event("session_start",diagnostic_context())
	get_viewport().size_changed.connect(layout_drive_controls)
	if OS.has_feature("mobile") and recovery.pending:
		show_recovery.call_deferred()

func clear_mode() -> void:
	abort_native_abba("mode changed")
	clear_native_preview()
	native_pose_bridge.reset()
	if is_instance_valid(part_browser):
		part_browser.hide()
		part_browser.queue_free()
		part_browser=null
	if device_report.active:
		device_report.cancel()
	local_hud_elapsed=1.0
	tab_rows.clear()
	tab_buttons.clear()
	catalog_bar=null
	drive_control_root=null
	if is_instance_valid(audio):
		audio.reset_vehicles()
	reset_drive_contacts()
	drive_input.require_release()
	drive_buttons.clear()
	editor_touches.clear()
	editor_origins.clear()
	gesture_used = false
	ghost = null
	ghost_key = ""
	if has_node("HUD/DriveControls"):
		var old_controls := get_node("HUD/DriveControls")
		old_controls.get_parent().remove_child(old_controls)
		old_controls.queue_free()
	vehicle = null
	assembly = null
	battle = null
	logistics = null
	track_run = null
	race = null
	challenge = null
	if is_instance_valid(world):
		remove_child(world)
		world.queue_free()
	world = Node3D.new()
	add_child(world)
	if is_instance_valid(panel):
		panel.get_parent().remove_child(panel)
		panel.queue_free()
	else:
		var layer := CanvasLayer.new()
		layer.name = "HUD"
		add_child(layer)
	panel = VBoxContainer.new()
	get_node("HUD").add_child(panel)
	panel.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	panel.offset_left = 12
	panel.offset_right = -12
	panel.offset_top = 10
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	status = Label.new()
	status.add_theme_font_size_override("font_size", 18)
	status.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	status.add_theme_color_override("font_shadow_color", Color.BLACK)
	status.add_theme_constant_override("shadow_offset_x", 1)
	status.add_theme_constant_override("shadow_offset_y", 2)
	panel.add_child(status)

func row(section: String = "") -> HBoxContainer:
	var scroll:=ScrollContainer.new()
	scroll.horizontal_scroll_mode=ScrollContainer.SCROLL_MODE_AUTO
	scroll.vertical_scroll_mode=ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size.y=60
	scroll.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	panel.add_child(scroll)
	var bar := HBoxContainer.new()
	bar.mouse_filter = Control.MOUSE_FILTER_PASS
	scroll.add_child(bar)
	if not section.is_empty():
		if not tab_rows.has(section):
			tab_rows[section]=[]
		tab_rows[section].append(scroll)
	return bar

func button(bar: HBoxContainer, title: String, callback: Callable) -> Button:
	var control := Button.new()
	control.text = l(title)
	control.custom_minimum_size = Vector2(64, 52)
	control.add_theme_font_size_override("font_size", 16)
	control.focus_mode = Control.FOCUS_NONE
	control.pressed.connect(callback)
	bar.add_child(control)
	return control

func show_editor() -> void:
	driving = false
	clear_mode()
	Ground.solid(world, Vector3(0, -0.58, 0), Vector3(45, 0.1, 45), Color(0.33, 0.42, 0.46))
	var grid_mesh := ImmediateMesh.new()
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = Color(0.56, 0.65, 0.68)
	grid_mesh.surface_begin(Mesh.PRIMITIVE_LINES, material)
	for i in range(-16, 18):
		var t := float(i) - 0.5
		grid_mesh.surface_add_vertex(Vector3(t, -0.51, -16.5))
		grid_mesh.surface_add_vertex(Vector3(t, -0.51, 16.5))
		grid_mesh.surface_add_vertex(Vector3(-16.5, -0.51, t))
		grid_mesh.surface_add_vertex(Vector3(16.5, -0.51, t))
	grid_mesh.surface_end()
	var grid := MeshInstance3D.new()
	grid.mesh = grid_mesh
	world.add_child(grid)
	preview = PartBatch.new()
	world.add_child(preview)
	cursor_node = Visuals.box(Vector3(1.02, 1.02, 1.02), Color(0.9, 0.85, 0.25, 0.32))
	cursor_node.mesh=cursor_node.mesh.duplicate()
	var mat: StandardMaterial3D = cursor_node.material_override
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	cursor_node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	world.add_child(cursor_node)
	mirror_cursor = Visuals.box(Vector3(1.02, 1.02, 1.02), Color(0.3, 0.8, 0.9, 0.30))
	mirror_cursor.mesh=mirror_cursor.mesh.duplicate()
	var mirror_mat: StandardMaterial3D = mirror_cursor.material_override
	mirror_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mirror_cursor.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	world.add_child(mirror_cursor)
	var quick := row()
	if shared_editing:
		button(quick,"Save shared copy",save_shared_copy)
		button(quick,"End shared build" if network.state=="Hosting" else "Leave shared build",func():
			if network.state=="Hosting":
				network.stop_build()
			else:
				network.close_room()
		)
	else:
		button(quick,"Test",func(): start_test.call_deferred())
		button(quick,"Save",save_design)
		button(quick,"Load",load_design)
		if not tutorial.active():
			button(quick,"My blueprints",show_user_library)
			if recovery.pending:
				button(quick,"Recover draft",show_recovery)
	var tabs:=row()
	var available_tabs:=["parts","tools"] if shared_editing else ["parts","modes","tools","settings"]
	for key in available_tabs:
		var tab:=button(tabs,{"parts":"Parts tab","modes":"Modes tab","tools":"Tools","settings":"Settings tab"}[key],func(): select_editor_tab(key))
		tab.toggle_mode=true
		tab_buttons[key]=tab
	if not editor_tab in available_tabs:
		editor_tab="parts"
	var catalog:=row("parts")
	catalog_bar=catalog
	fill_catalog()
	var edits:=row("parts")
	button(edits,"Place",place)
	button(edits,"Delete",delete_part)
	button(edits,"Rotate Y",func(): rotate_part(Vector3.UP))
	button(edits,"Rotate X",func(): rotate_part(Vector3.RIGHT))
	button(edits,"Rotate Z",func(): rotate_part(Vector3.BACK))
	button(edits,"X-",func(): move_cursor(Vector3i.LEFT))
	button(edits,"X+",func(): move_cursor(Vector3i.RIGHT))
	button(edits,"Z-",func(): move_cursor(Vector3i.FORWARD))
	button(edits,"Z+",func(): move_cursor(Vector3i.BACK))
	button(edits,"Y-",func(): move_cursor(Vector3i.DOWN))
	button(edits,"Y+",func(): move_cursor(Vector3i.UP))
	var tools:=row("tools")
	button(tools,"Mirror",func(): symmetry=not symmetry; update_status())
	button(tools,"Copy part",copy_part)
	button(tools,"Paint",show_paint_dialog)
	button(tools,"Weapon setup",show_weapon_setup)
	button(tools,"Wheel setup",show_wheel_setup)
	button(tools,"Transmission",show_transmission_setup)
	button(tools,"Actuator setup",show_actuator_setup)
	button(tools,"Logic settings",edit_logic)
	button(tools,"Logic board",show_logic_board)
	if shared_editing:
		if network.state=="Hosting":
			button(tools,"Undo",func(): network.submit_build({"type":"undo"}))
			button(tools,"Redo",func(): network.submit_build({"type":"redo"}))
	else:
		button(tools,"Undo",undo_edit)
		button(tools,"Redo",redo_edit)
		var groups:=row("tools")
		button(groups,"Group start",begin_group)
		button(groups,"Group copy",copy_group)
		button(groups,"Group paste",paste_group)
		button(groups,"Group clear",func(): group_active=false; update_status())
		button(groups,"Export",export_design)
		button(groups,"Import",import_design)
		button(groups,"Load shared copy",load_shared_copy)
		var modes:=row("modes")
		button(modes,"Sandbox",func(): selected_mode="sandbox"; update_status())
		button(modes,"Range",func(): selected_mode="battle"; update_status())
		button(modes,"Battle",func(): selected_mode="arena"; update_status())
		button(modes,"Delivery",func(): selected_mode="cargo"; update_status())
		button(modes,"Trials / races",select_track_dialog)
		button(modes,"Freight",func(): selected_mode="freight"; update_status())
		button(modes,"Convoy",func(): selected_mode="convoy"; update_status())
		button(modes,"Multiplayer",show_network_dialog)
		var demos:=row("modes")
		button(demos,"Vehicle library",show_vehicle_library)
		button(demos,"Starter",func(): load_template("starter"))
		button(demos,"Empty",func(): replace_design(false))
		var prefs:=row("settings")
		button(prefs,"Graphics",show_graphics_settings)
		button(prefs,"Device report",show_device_report)
		button(prefs,"Copy log",copy_full_log)
		button(prefs,"Audio",show_audio_settings)
		button(prefs,"Touch controls",show_touch_settings)
		button(prefs,"Gamepad settings",show_gamepad_settings)
		button(prefs,"RU/EN",toggle_language)
		button(prefs,"Slot",cycle_slot)
		button(prefs,"Career" if settings.career else "Creative",toggle_career)
		button(prefs,"Lessons",show_lessons)
		button(prefs,"Results",show_results)
	var camera_tools:=row("tools")
	button(camera_tools,"Orbit -",func(): orbit-=0.35; update_editor_camera())
	button(camera_tools,"Orbit +",func(): orbit+=0.35; update_editor_camera())
	button(camera_tools,"Zoom -",func(): zoom=maxf(5,zoom-2); update_editor_camera())
	button(camera_tools,"Zoom +",func(): zoom=minf(30,zoom+2); update_editor_camera())
	select_editor_tab(editor_tab)
	add_tutorial_bar()
	redraw()
	update_editor_camera()

func move_cursor(direction: Vector3i) -> void:
	if Blueprint.in_bounds(cursor + direction):
		cursor += direction
		cursor_node.position = Vector3(cursor)
		update_status()
		update_editor_camera()

func place() -> void:
	if shared_editing:
		network.submit_build({"type":"place","cell":[cursor.x,cursor.y,cursor.z],"kind":kind,"yaw":yaw,"mirror":symmetry})
		return
	if not Career.available(kind,career_results.total_stars(),settings.career and not tutorial.active()):
		status.text = l("Locked part: %s") % l(Catalog.TYPES[kind]["name"])
		return
	var before: Dictionary = model.encode()
	if Commands.place(model, cursor, kind, yaw, symmetry):
		history.record(before, model.encode())
		redraw()
	else:
		status.text = l("Cannot place: occupied cell or construction limit.")

func rotate_part(axis: Vector3 = Vector3.UP) -> void:
	if shared_editing and model.has_cell(cursor):
		submit_shared_part("rotate",{"axis":0 if axis==Vector3.RIGHT else (1 if axis==Vector3.UP else 2)})
		return
	var before: Dictionary = model.encode()
	if model.has_cell(cursor):
		if Commands.rotate(model, cursor, symmetry, axis):
			history.record(before, model.encode())
			redraw()
		else:
			status.text = l("Rotation blocked.")
	else:
		yaw = Orientation.turn(yaw, axis)
		update_status()

func redraw() -> void:
	if not driving and not shared_editing and not tutorial.active() and OS.has_feature("mobile"):
		recovery.changed()
	var records: Dictionary={}
	for cell in model.parts:
		var data: Dictionary=model.parts[cell]
		records[data["id"]]={"kind":data["kind"],"paint":data.get("paint",0),"pose":Transform3D(Orientation.basis(data["yaw"]),Vector3(cell))}
	preview.sync(records)
	cursor_node.position=Vector3(cursor)
	update_status()

func update_status() -> void:
	status.text = l("BUILD | %s | %s | %s | %d/24 | %d/%d | Slot %d | Mirror %s | %d FPS | Shadows %s") % [l(selected_mode.to_upper()), l(Catalog.TYPES[kind]["name"]), str(cursor), yaw + 1, model.parts.size(), Blueprint.LIMIT, slot + 1, l("ON" if symmetry else "OFF"), Engine.max_fps, l("ON" if light_node.shadow_enabled else "OFF")]
	if shared_editing:
		status.text = l("Shared build · revision %d · %d players") % [network.build_revision,network.players.size()] + " | "+str(cursor)+" | "+l(Catalog.TYPES[kind]["name"])+" | %d/128" % model.parts.size()
		if network.build_waiting:
			status.text += " | "+l("Waiting for host…")
		if not network.build_message.is_empty():
			status.text += " | "+l(network.build_message)
		update_ghost()
		return
	status.text += " | " + l("Career" if settings.career else "Creative")
	if settings.career:
		status.text += " ★%d" % career_results.total_stars()
	if group_active:
		status.text += " | " + str(group_anchor)
	update_ghost()
	refresh_tutorial_hint()

func update_editor_camera() -> void:
	var target := Vector3(cursor) * 0.55
	camera.position = target + Vector3(sin(orbit) * cos(pitch), sin(pitch), -cos(orbit) * cos(pitch)) * zoom
	camera.look_at(target)

func save_design() -> void:
	if tutorial.active():
		status.text = l("Lesson designs are temporary.")
		return
	status.text = l("Blueprint saved.") if Store.save_blueprint(model, slot) else l("Save failed.")

func load_design() -> void:
	if tutorial.active():
		status.text = l("Lesson designs are temporary.")
		return
	var before: Dictionary = model.encode()
	if Store.load_blueprint(model, slot):
		history.record(before, model.encode())
		redraw()
		status.text = l("Blueprint loaded.")
	else:
		status.text = l("No valid blueprint found.")

func start_test() -> void:
	if OS.has_feature("mobile") and user_library_allowed():
		recovery.flush(model)
	if network.state!="Offline":
		network.close_room()
	if tutorial.active():
		if not tutorial.build_ready(model):
			status.text = l("Complete the construction task first.")
			return
		selected_mode = tutorial.mode()
	var locked := Career.locked_part(model,career_results.total_stars(),settings.career and not tutorial.active())
	if not locked.is_empty():
		status.text = l("Locked part: %s") % l(Catalog.TYPES[locked]["name"])
		return
	if settings.career and selected_mode in ["track","race"] and career_results.total_stars() < Career.track_requirement(selected_track):
		status.text = l("Track locked.")
		return
	var error: String = model.drive_error()
	if not error.is_empty():
		status.text = l(error)
		return
	var required := "weapon" if selected_mode in ["battle", "arena"] else ("cargo" if selected_mode == "cargo" else ("equipment" if selected_mode == "freight" else ""))
	if selected_mode == "convoy":
		var usable := false
		for part in model.parts.values():
			if part["kind"] == "platform" or Catalog.TYPES[part["kind"]].has("equipment"):
				usable = true
		if not usable:
			status.text = l("Add a platform or cargo equipment.")
			return
	if not required.is_empty():
		var found := false
		for part in model.parts.values():
			if Catalog.TYPES[part["kind"]].get(required, false):
				found = true
		if not found:
			status.text = l("Add a %s module first.") % l("Weapon" if required == "weapon" else ("Equipment" if required == "equipment" else "Cargo"))
			return
	driving = true
	clear_mode()
	if selected_mode in ["track","race"]:
		TrackWorld.create(world, selected_track)
	elif selected_mode == "convoy":
		Convoy.create_world(world)
	else:
		Ground.create(world)
	spawn_vehicle()
	if not driving:
		return
	status.text = l("%s | WASD / arrows / gamepad / touch | F to fire") % l(selected_mode.to_upper())
	var top := row()
	button(top, "Build", func(): show_editor.call_deferred())
	button(top, "Reset", func(): spawn_vehicle.call_deferred())
	button(top,"Audio",show_audio_settings)
	button(top,"Graphics",show_graphics_settings)
	button(top,"Device report",show_device_report)
	button(top,"Copy log",copy_full_log)
	if OS.get_name()=="Android" and selected_mode=="sandbox" and native_pose_bridge.available():
		var preview_button:=button(top,"Native preview",request_native_preview)
		preview_button.text="GLES3: кадр" if settings.locale=="ru" else "GLES3: preview"
		var batch_button:=button(top,"Native batch",func(): request_native_preview(true))
		batch_button.text="GLES3: тест 30 кадров" if settings.locale=="ru" else "GLES3: 30-frame test"
		if RenderingServer.get_current_rendering_method()=="gl_compatibility":
			var gpu_button:=button(top,"Native GPU preview",func(): request_native_preview(false,true))
			gpu_button.text="GLES3: GPU-кадр" if settings.locale=="ru" else "GLES3: GPU frame"
			var stream_button:=button(top,"Native GPU stream",toggle_native_stream)
			stream_button.text="GLES3: рендерер (тест)" if settings.locale=="ru" else "GLES3: renderer (test)"
			var abba_button:=button(top,"Native ABBA",toggle_native_abba)
			abba_button.text="GLES3: авто A/B" if settings.locale=="ru" else "GLES3: auto A/B"
			var copy_abba:=button(top,"Copy A/B",copy_native_abba)
			copy_abba.text="Копировать A/B" if settings.locale=="ru" else "Copy A/B"
	button(top,"Touch controls",show_touch_settings)
	button(top,"Gamepad settings",show_gamepad_settings)
	if assembly.transmission.config["mode"]=="manual":
		button(top,"Gear -",func(): assembly.shift_gear(-1))
		button(top,"Gear +",func(): assembly.shift_gear(1))
	for link in assembly.link_states:
		if link["type"] == "hitch":
			button(top, "Hitch", toggle_hitch)
			break
	if not assembly.actuators().is_empty():
		var mechanisms := row()
		button(mechanisms, "Mechanism", func(): assembly.select_actuator(1))
		button(mechanisms, "Move -", func(): assembly.adjust_actuator(-1))
		button(mechanisms, "Move +", func(): assembly.adjust_actuator(1))
	if not assembly.switch_ids().is_empty():
		var power_row := row()
		button(power_row, "Power switch", toggle_power)
		button(power_row, "Select switch", func(): assembly.select_switch())
		button(power_row, "Toggle switch", func(): assembly.toggle_selected_switch())
	if is_instance_valid(logistics):
		var freight_controls := row()
		button(freight_controls, "Equipment", func(): logistics.select_next())
		button(freight_controls, "Attach / release", func(): logistics.toggle())
		button(freight_controls, "Reel in", func(): logistics.adjust_length(-1))
		button(freight_controls, "Pay out", func(): logistics.adjust_length(1))
		if selected_mode == "convoy":
			button(freight_controls,"Select cargo",func(): logistics.select_cargo())
			button(freight_controls,"Secure / release",func(): logistics.secure())
	if assembly.automation.configured:
		var logic_controls := row()
		button(logic_controls, "Automation", func(): assembly.automation.enabled = not assembly.automation.enabled)
		button(logic_controls, "Channel", func(): manual_channel = manual_channel % LogicConfig.CHANNELS + 1)
		button(logic_controls, "Signal", func(): assembly.automation.toggle_input(manual_channel))
		button(logic_controls, "Auto drive", func(): assembly.automation.drive_enabled = not assembly.automation.drive_enabled)
	telemetry = Label.new()
	telemetry.add_theme_font_size_override("font_size", 18)
	telemetry.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	panel.add_child(telemetry)
	add_tutorial_bar()
	var inputs := [["left","LEFT"],["right","RIGHT"],["reverse","REVERSE"],["brake","BRAKE"],["gas","GAS"]]
	if selected_mode in ["battle","arena"]:
		button(top,"Reload",reload_weapons)
		button(top,"Weapon group",func(): weapon_group=(weapon_group+1)%5)
		inputs.append(["fire","FIRE"])
	create_drive_controls(inputs)

func spawn_vehicle() -> void:
	abort_native_abba("vehicle reset")
	clear_native_preview()
	native_pose_bridge.reset()
	trace.reset_window()
	trace.event("vehicle_spawn",{"mode":selected_mode,"parts":model.parts.size()})
	weapon_group=0
	audio.reset_vehicles()
	audio_progress = -1
	audio_outcome = ""
	reset_drive_contacts()
	drive_input.require_release()
	mission_recorded = false
	if is_instance_valid(race):
		world.remove_child(race)
		race.queue_free()
		race = null
	if is_instance_valid(track_run):
		world.remove_child(track_run)
		track_run.queue_free()
		track_run = null
	if is_instance_valid(logistics):
		world.remove_child(logistics)
		logistics.queue_free()
		logistics = null
	if is_instance_valid(assembly):
		world.remove_child(assembly)
		assembly.queue_free()
	vehicle = null
	if is_instance_valid(battle):
		world.remove_child(battle)
		battle.queue_free()
		battle = null
	if is_instance_valid(challenge):
		world.remove_child(challenge)
		challenge.queue_free()
	challenge = Challenge.new()
	world.add_child(challenge)
	challenge.setup(selected_mode)
	challenge.language = settings.locale
	assembly = Assembly.new()
	world.add_child(assembly)
	if not assembly.setup(model, Vector3(0, 1.6, 0)):
		show_editor()
		status.text = l("Assembly failed.")
		return
	vehicle = assembly.driver
	if selected_mode == "track":
		track_run = TrackRun.new()
		world.add_child(track_run)
		track_run.language = settings.locale
		track_run.setup(selected_track)
	elif selected_mode == "race":
		race = Race.new()
		world.add_child(race)
		race.language = settings.locale
		race.setup(assembly,selected_track)
	if selected_mode == "freight":
		logistics = Logistics.new()
		world.add_child(logistics)
		logistics.language = settings.locale
		logistics.setup(assembly)
	elif selected_mode == "convoy":
		logistics = Convoy.new()
		world.add_child(logistics)
		logistics.language = settings.locale
		logistics.setup(assembly)
	if selected_mode == "arena":
		battle = Battle.new()
		world.add_child(battle)
		battle.language = settings.locale
		battle.setup(assembly)
	if tutorial.active():
		tutorial.begin_drive(assembly)
	audio.register_vehicle(assembly)
	if is_instance_valid(race):
		for item in race.participants:
			if item["id"] != 0:
				audio.register_vehicle(item["assembly"])
	if is_instance_valid(battle):
		for enemy in battle.enemies:
			audio.register_vehicle(enemy)
	camera.position = vehicle.position + Vector3(0, 5, -9)
	camera.look_at(vehicle.position + Vector3.UP)

func active(id: String) -> bool:
	return held.has(id) or touches.values().has(id)

func drive_controls_permitted() -> bool:
	return drive_focused and not drive_paused and not gamepad_dialog_open

func reset_drive_contacts() -> void:
	held.clear()
	touches.clear()
	touch_contacts.clear()

func read_drive_input() -> Dictionary:
	if native_abba.active:
		return {"throttle":0.0,"steer":0.0,"brake":true,"fire":false}
	var digital: Dictionary={
		"gas":active("gas") or Input.is_physical_key_pressed(KEY_W) or Input.is_physical_key_pressed(KEY_UP),
		"reverse":active("reverse") or Input.is_physical_key_pressed(KEY_S) or Input.is_physical_key_pressed(KEY_DOWN),
		"left":active("left") or Input.is_physical_key_pressed(KEY_A) or Input.is_physical_key_pressed(KEY_LEFT),
		"right":active("right") or Input.is_physical_key_pressed(KEY_D) or Input.is_physical_key_pressed(KEY_RIGHT),
		"brake":active("brake") or Input.is_physical_key_pressed(KEY_SPACE),
		"fire":active("fire") or Input.is_physical_key_pressed(KEY_F)}
	var pads:=Input.get_connected_joypads()
	pads.sort()
	var chosen: int=pads[0] if settings.gamepad_enabled and not pads.is_empty() else -1
	if chosen!=drive_pad_id:
		drive_pad_id=chosen
		drive_input.require_release()
	var pad: Dictionary={}
	if chosen>=0:
		pad={"steer":Input.get_joy_axis(chosen,JOY_AXIS_LEFT_X),
			"gas":Input.get_joy_axis(chosen,JOY_AXIS_TRIGGER_RIGHT),
			"reverse":Input.get_joy_axis(chosen,JOY_AXIS_TRIGGER_LEFT),
			"brake":Input.is_joy_button_pressed(chosen,JOY_BUTTON_A),
			"fire":Input.is_joy_button_pressed(chosen,JOY_BUTTON_RIGHT_SHOULDER)}
	var command:=DriveInput.mix(digital,pad,settings.gamepad_dead_zone,settings.gamepad_trigger_dead_zone,settings.gamepad_invert_steer)
	return drive_input.gate(command,drive_controls_permitted())

func _physics_process(_delta: float) -> void:
	if not driving or (not network_driving and not is_instance_valid(vehicle)):
		return
	var begin:=Time.get_ticks_usec()
	run_drive_tick(_delta)
	if native_abba.active:
		abba_ticks+=1
	if not network_driving and selected_mode=="sandbox" and is_instance_valid(assembly) and assembly.bodies.size()==1:
		var prior: String=native_pose_bridge.state
		native_pose_bridge.step(vehicle,world)
		if native_pose_bridge.state!=prior:
			trace.event("native_pose_bridge",{"state":native_pose_bridge.state,"sequence":native_pose_bridge.last_sequence,"vertices":native_pose_bridge.geometry_vertices,"triangles":native_pose_bridge.geometry_triangles,"error":native_pose_bridge.last_error})
	elif native_pose_bridge.body_id!=0:
		native_pose_bridge.reset()
	trace.physics_tick(Time.get_ticks_usec()-begin)

func run_drive_tick(_delta: float) -> void:
	var command:=read_drive_input()
	var throttle: float=command["throttle"]
	var steer: float=command["steer"]
	var braking: bool=command["brake"]
	var firing: bool=command["fire"]
	if network_driving:
		network.submit_input(throttle,steer,braking,_delta,firing)
		return
	assembly.step_damage(_delta)
	if is_instance_valid(race) and (race.waiting() or race.finished or race.failed):
		assembly.apply_input(0,0,true,_delta)
	else:
		assembly.apply_input(throttle, steer, braking, _delta)
	if is_instance_valid(race):
		race.tick(_delta)
		if race.finished:
			record_mission("race_"+selected_track,race.elapsed,assembly.damage.total_ratio(),race.place)
	elif is_instance_valid(track_run):
		track_run.tick(_delta, vehicle, assembly.damage.total_ratio(), assembly.combat_disabled())
		if track_run.finished and not track_run.result_saved:
			track_run.result_saved = true
			var records = career_results if settings.career else results
			var path: String = Career.PATH if settings.career else Results.PATH
			if records.submit(selected_track, maxf(track_run.elapsed,0.001), track_run.integrity):
				if not records.save_results(path):
					status.text = l("Results save failed.")
	elif is_instance_valid(logistics):
		logistics.tick(_delta)
		if logistics.finished:
			var integrity: float = logistics.integrity/100.0 if selected_mode == "freight" else convoy_integrity()
			record_mission(selected_mode,logistics.elapsed,integrity)
	elif is_instance_valid(battle):
		battle.tick(_delta, firing,weapon_group)
		if battle.finished:
			record_mission("arena",battle.elapsed,assembly.damage.total_ratio())
	else:
		if selected_mode=="cargo":
			challenge.tick(_delta,vehicle,firing,assembly.cargo_bodies(),assembly.damage.cargo_ratio(),assembly,weapon_group)
		elif selected_mode=="battle":
			challenge.tick(_delta,vehicle,firing,[],1.0,assembly,weapon_group)
		else:
			challenge.elapsed+=_delta
		if challenge.finished and selected_mode in ["battle","cargo"]:
			record_mission(selected_mode,challenge.elapsed,challenge.cargo_integrity if selected_mode == "cargo" else assembly.damage.total_ratio())
	if tutorial.active():
		if tutorial.observe(assembly,logistics,_delta):
			tutorial.save_progress()
			audio.event("finish",vehicle.global_position,0.8)
		refresh_tutorial_hint()
	update_audio_feedback()
	if vehicle.position.y < -15.0 and not is_instance_valid(track_run) and not is_instance_valid(race) and selected_mode != "convoy":
		spawn_vehicle()

func clear_native_preview()->void:
	stop_native_stream()
	var was_pending:=native_preview_pending
	native_preview_pending=false
	native_preview_size=Vector2i.ZERO
	if is_instance_valid(native_preview_texture):
		native_preview_texture.texture=null
	native_preview_texture=null
	if is_instance_valid(native_preview_dialog):
		native_preview_dialog.hide()
		if native_preview_dialog.get_parent()!=null:
			native_preview_dialog.get_parent().remove_child(native_preview_dialog)
		native_preview_dialog.queue_free()
	native_preview_dialog=null
	if is_instance_valid(native_preview_owner):
		if native_preview_shared:
			# Detach the canvas before destroying the imported RID. This
			# command runs after prior queued drawing on the render thread.
			RenderingServer.force_sync()
			RenderingServer.call_on_render_thread(Callable(native_preview_owner,"release_shared_texture"))
			RenderingServer.force_sync()
		if was_pending:
			native_preview_owner.call("stop_preview")
	native_preview_owner=null
	native_preview_shared=false

func request_native_preview(batch:bool=false,shared:bool=false)->void:
	if native_abba.active:
		return
	if native_preview_pending or not driving or network_driving or selected_mode!="sandbox":
		return
	if device_report.active:
		status.text="GLES3: stop device measurement first."
		return
	clear_native_preview()
	var pixels:=DisplayServer.window_get_size()
	var eye:=camera.global_position
	var target:=camera.global_position-camera.global_basis.z
	if not native_pose_bridge.request_preview(pixels,eye,target,batch,shared):
		status.text="GLES3: preview unavailable (scene, size or renderer)."
		trace.event("native_preview",{"state":"rejected","size":str(pixels),"shared":shared})
		return
	native_preview_owner=native_pose_bridge.sink
	native_preview_shared=shared
	native_preview_pending=true
	native_preview_size=pixels
	status.text="GLES3: rendering 30 frames..." if batch else "GLES3: rendering diagnostic frame..."
	trace.reset_window()

func poll_native_preview()->void:
	if not native_preview_pending:
		return
	if not is_instance_valid(native_preview_owner) or native_preview_owner!=native_pose_bridge.sink:
		clear_native_preview()
		return
	var state:=int(native_preview_owner.call("preview_state"))
	if state==1:
		return
	native_preview_pending=false
	var message:=str(native_preview_owner.call("preview_message"))
	trace.event("native_preview",{"state":state,"message":message,"shared":native_preview_shared})
	trace.reset_window()
	if state!=2:
		if is_instance_valid(status):
			status.text="GLES3: "+message
		clear_native_preview()
		return
	var texture:Texture2D
	if native_preview_shared:
		RenderingServer.call_on_render_thread(Callable(native_preview_owner,"wrap_shared_texture").bind(native_preview_size.x,native_preview_size.y))
		RenderingServer.force_sync()
		var rid:RID=native_preview_owner.call("shared_rid")
		if not rid.is_valid():
			status.text="GLES3: GPU texture import failed; use diagnostic preview."
			clear_native_preview()
			return
		var borrowed=NativeGpuTexture.new()
		borrowed.borrowed_rid=rid
		borrowed.dimensions=native_preview_size
		texture=borrowed
	else:
		var bytes:PackedByteArray=native_preview_owner.call("take_preview")
		if bytes.size()!=native_preview_size.x*native_preview_size.y*4:
			status.text="GLES3: invalid frame size"
			clear_native_preview()
			return
		var image:=Image.create_from_data(native_preview_size.x,native_preview_size.y,false,Image.FORMAT_RGBA8,bytes)
		image.flip_y()
		texture=ImageTexture.create_from_image(image)
	native_preview_dialog=AcceptDialog.new()
	native_preview_dialog.title="GLES3 — GPU frame" if native_preview_shared else "GLES3 — diagnostic frame"
	native_preview_dialog.dialog_text=message
	var rect:=TextureRect.new()
	rect.texture=texture
	rect.flip_v=native_preview_shared
	rect.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
	rect.stretch_mode=TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	rect.custom_minimum_size=Vector2(640,360)
	rect.mouse_filter=Control.MOUSE_FILTER_IGNORE
	native_preview_texture=rect
	native_preview_dialog.add_child(rect)
	native_preview_dialog.confirmed.connect(clear_native_preview.call_deferred)
	native_preview_dialog.canceled.connect(clear_native_preview.call_deferred)
	add_child(native_preview_dialog)
	native_preview_dialog.popup_centered_ratio(0.8)

func stop_native_stream()->void:
	var was_active:=native_render_gate.active()
	# Restore the stock scene BEFORE detaching the native image.
	native_render_gate.release()
	if was_active:
		if device_report.active:
			device_report.cancel()
		quality.reset_samples()
		trace.reset_window()
		trace.event("native_backend",{"backend":"godot","stock_3d":true})
	if is_instance_valid(native_stream_layer):
		native_stream_layer.hide()
		if native_stream_layer.get_parent()!=null:
			native_stream_layer.get_parent().remove_child(native_stream_layer)
		native_stream_layer.queue_free()
	native_stream_layer=null
	if is_instance_valid(native_stream_owner):
		# No new present requests after this call; detach, drain the
		# render queue, retire host GPU use, then stop the native owner.
		RenderingServer.force_sync()
		RenderingServer.call_on_render_thread(Callable(native_stream_owner,"release_stream"))
		RenderingServer.force_sync()
		trace.event("native_stream_stop",{"stats":native_stream_owner.call("stream_stats")})
		native_stream_owner.call("stop_preview")
	native_stream_owner=null
	native_stream_elapsed=0.0
	native_stream_size=Vector2i.ZERO
	native_stream_last_stats=PackedInt64Array()

func native_exclusive_eligible(check_design:bool=false)->bool:
	if not driving or network_driving or selected_mode!="sandbox" or drive_paused or not is_instance_valid(vehicle) or not is_instance_valid(assembly):
		return false
	if assembly.bodies.size()!=1 or not is_equal_approx(assembly.damage.total_ratio(),1.0) or vehicle.get_meta("runtime_parts",{}).size()!=15:
		return false
	# Keep the experimental renderer restricted to known opaque starter
	# geometry and a fixed quality tier until material parity is verified.
	if settings.graphics_profile!="high" or not settings.shadows or not is_equal_approx(get_viewport().scaling_3d_scale,1.0):
		return false
	if check_design:
		var starter=Blueprint.new()
		starter.starter()
		if starter.parts.size()!=model.parts.size():
			return false
		for cell in starter.parts:
			if not model.parts.has(cell):
				return false
			var a:Dictionary=starter.parts[cell]
			var b:Dictionary=model.parts[cell]
			if a["kind"]!=b["kind"] or a["yaw"]!=b["yaw"] or a.get("paint",0)!=b.get("paint",0):
				return false
	return true

func native_backend()->String:
	if native_render_gate.active():
		return "native_gles3_experimental"
	return "native_starting" if is_instance_valid(native_stream_owner) else "godot"

func toggle_native_stream(from_abba:bool=false)->void:
	if native_abba.active and not from_abba:
		abort_native_abba("manual renderer switch")
		return
	if is_instance_valid(native_stream_owner):
		stop_native_stream()
		status.text="GLES3: stock renderer restored"
		return
	if device_report.active:
		return
	if not native_exclusive_eligible(true) or get_viewport().disable_3d:
		status.text="GLES3: requires intact starter, sandbox, High and shadows."
		return
	clear_native_preview()
	var pixels:=DisplayServer.window_get_size()
	var eye:=camera.global_position
	if not native_pose_bridge.start_stream(pixels,eye,eye-camera.global_basis.z):
		status.text="GLES3: stream unavailable"
		return
	native_stream_owner=native_pose_bridge.sink
	native_stream_size=pixels
	native_stream_elapsed=0.0
	trace.event("native_stream_start",{"size":str(pixels),"stock_3d":true})
	status.text="GLES3: starting GPU stream..."

func update_native_stream(delta:float)->void:
	if not is_instance_valid(native_stream_owner):
		return
	if native_stream_owner!=native_pose_bridge.sink or not native_exclusive_eligible() or DisplayServer.window_get_size()!=native_stream_size:
		stop_native_stream()
		status.text="GLES3: scene or quality changed; Godot restored"
		return
	var state:=int(native_stream_owner.call("preview_state"))
	if state!=1:
		var message:=str(native_stream_owner.call("preview_message"))
		stop_native_stream()
		status.text="GLES3: "+message
		return
	var eye:=camera.global_position
	if not native_stream_owner.call("update_stream",eye,eye-camera.global_basis.z):
		stop_native_stream()
		status.text="GLES3: stream fault; Godot restored"
		return
	native_stream_owner.call("queue_present")
	var stats:PackedInt64Array=native_stream_owner.call("stream_stats")
	if stats.size()!=5:
		stop_native_stream()
		return
	if native_render_gate.active() and not native_render_gate.observe(stats[1],Time.get_ticks_msec()):
		stop_native_stream()
		status.text="GLES3: frame watchdog; Godot restored"
		return
	native_stream_elapsed+=delta
	if not is_instance_valid(native_stream_layer):
		if native_stream_owner.call("stream_ready"):
			RenderingServer.force_sync()
			var rid:RID=native_stream_owner.call("stream_rid")
			if not rid.is_valid():
				stop_native_stream()
				return
			var borrowed=NativeGpuTexture.new()
			borrowed.borrowed_rid=rid
			borrowed.dimensions=native_stream_size
			native_stream_layer=CanvasLayer.new()
			native_stream_layer.layer=0
			add_child(native_stream_layer)
			var rect:=TextureRect.new()
			rect.texture=borrowed
			rect.flip_v=true
			rect.expand_mode=TextureRect.EXPAND_IGNORE_SIZE
			rect.stretch_mode=TextureRect.STRETCH_SCALE
			rect.mouse_filter=Control.MOUSE_FILTER_IGNORE
			native_stream_layer.add_child(rect)
			rect.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
			if not native_render_gate.activate(get_viewport(),rid.is_valid(),stats[1],Time.get_ticks_msec()):
				stop_native_stream()
				status.text="GLES3: invalid first frame; Godot restored"
				return
			quality.reset_samples()
			trace.reset_window()
			trace.event("native_backend",{"backend":"native_gles3_experimental","stock_3d":false})
			status.text="GLES3: experimental native renderer; Godot 3D disabled"
		elif native_stream_elapsed>10.0:
			stop_native_stream()
			status.text="GLES3: GPU stream startup timed out"
			return
	if native_stream_elapsed>=2.0 and is_instance_valid(native_stream_layer):
		native_stream_elapsed=0.0
		trace.event("native_stream",{"published":stats[0],"last_presented_serial":stats[1],"dropped":stats[2],"distinct_acquired":stats[3],"blocked":stats[4],"readbacks":0,"stock_3d":not get_viewport().disable_3d})
		native_stream_last_stats=stats

func abba_key()->String:
	var info:Dictionary=diagnostic_context()
	for key in ["backend","stock_3d"]:
		info.erase(key)
	return str(info)

func abort_native_abba(reason:String)->void:
	if not native_abba.active:
		return
	native_abba.abort(reason)
	stop_native_stream()
	reset_drive_contacts()
	drive_input.require_release()
	trace.event("native_abba_aborted",{"reason":reason})
	if is_instance_valid(status):
		status.text="A/B: "+reason

func toggle_native_abba()->void:
	if native_abba.active:
		abort_native_abba("cancelled by user")
		return
	if OS.get_name()!="Android" or RenderingServer.get_current_rendering_method()!="gl_compatibility" or not native_exclusive_eligible(true) or Engine.physics_ticks_per_second!=120 or settings.fps!=120 or device_report.active or not drive_controls_permitted():
		status.text="A/B: requires starter sandbox, High, shadows, 120 FPS and 120 Hz."
		return
	# Reset once before the four stationary passes. No changes to user design.
	spawn_vehicle()
	if not native_exclusive_eligible(true):
		status.text="A/B: reset failed."
		return
	reset_drive_contacts()
	drive_input.require_release()
	abba_ticks=0
	abba_anchor=vehicle.global_position+Vector3.UP
	abba_anchor_locked=false
	abba_body_id=vehicle.get_instance_id()
	abba_window=DisplayServer.window_get_size()
	abba_context_key=abba_key()
	native_abba.start(diagnostic_context())
	trace.event("native_abba_start",{"order":"ABBA","warmup":NativeABBA.WARMUP,"seconds":NativeABBA.DURATION})
	status.text="A/B: Godot warmup; vehicle braked."

func copy_native_abba()->void:
	if native_abba.complete:
		DisplayServer.clipboard_set(native_abba.text())
		status.text="A/B report copied."
	elif not native_abba.active:
		status.text=native_abba.text()

func update_native_abba(delta:float)->void:
	if not native_abba.active:
		return
	if not native_exclusive_eligible() or not drive_controls_permitted() or vehicle.get_instance_id()!=abba_body_id or abba_window!=DisplayServer.window_get_size() or abba_key()!=abba_context_key:
		abort_native_abba("scene, settings or window changed")
		return
	if not abba_anchor_locked and native_abba.stage=="measure":
		abba_anchor=vehicle.global_position+Vector3.UP
		abba_anchor_locked=true
	if abba_anchor_locked and vehicle.global_position.distance_to(abba_anchor-Vector3.UP)>0.25:
		abort_native_abba("vehicle moved from stationary fixture")
		return
	var angle:float=native_abba.camera_angle()
	camera.global_position=abba_anchor+Vector3(9.0*sin(angle),4.0,-9.0*cos(angle))
	camera.look_at(abba_anchor)
	update_native_stream(delta)
	var counters:=PackedInt64Array()
	if is_instance_valid(native_stream_owner):
		counters=native_stream_owner.call("stream_stats")
	var action:String=native_abba.observe(delta,native_backend(),counters,abba_ticks)
	if action=="abort":
		stop_native_stream()
		reset_drive_contacts()
		drive_input.require_release()
		trace.event("native_abba_aborted",{"reason":native_abba.reason})
		status.text=native_abba.text()
	elif action=="next":
		trace.event("native_abba_pass",native_abba.results.back())
		if native_abba.expected()=="godot":
			stop_native_stream()
		elif not is_instance_valid(native_stream_owner):
			toggle_native_stream(true)
			if not is_instance_valid(native_stream_owner):
				abort_native_abba("native backend refused startup")
	elif action=="done":
		stop_native_stream()
		reset_drive_contacts()
		drive_input.require_release()
		trace.event("native_abba_complete",native_abba.summary())
		status.text="A/B complete. Copy A/B to export report."
	if native_abba.active:
		status.text="A/B %d/4 | %s | %s %.1f s"%[native_abba.index+1,native_abba.expected(),native_abba.stage,native_abba.elapsed]

func _process(delta: float) -> void:
	poll_native_preview()
	if trace.observe(delta):
		trace.sample(diagnostic_context(),get_viewport(),quality.report())
	update_performance(delta)
	update_device_report(delta)
	if OS.has_feature("mobile") and user_library_allowed():
		recovery.tick(delta,model)
	if is_instance_valid(audio):
		audio.update(delta)
	if network_driving or not driving or not is_instance_valid(vehicle):
		abort_native_abba("session changed")
		if is_instance_valid(native_stream_owner):
			stop_native_stream()
	if network_driving:
		update_network_camera(delta)
		return
	if driving and is_instance_valid(vehicle):
		var forward := vehicle.global_basis.z
		forward.y = 0
		if forward.length_squared() < 0.01:
			forward = Vector3.BACK
		forward = forward.normalized()
		var target := vehicle.global_position + Vector3.UP * 1.0
		var desired := target - forward * 9.0 + Vector3.UP * 4.0
		if native_abba.active:
			update_native_abba(delta)
		else:
			camera.position = camera.position.lerp(desired, 1.0 - exp(-6.0 * delta))
			camera.look_at(target)
			update_native_stream(delta)
		local_hud_elapsed+=delta
		if local_hud_elapsed<0.2:
			return
		local_hud_elapsed=0.0
		telemetry.text = l("%.1f km/h | %s") % [vehicle.linear_velocity.length() * 3.6, mode_summary() + " | " + l("Integrity") + " %d%%" % roundi(assembly.damage.total_ratio() * 100.0)]
		telemetry.text+=" | "+gear_label(assembly.transmission.config["mode"],assembly.transmission.displayed_gear)
		if assembly.transmission.shift_left>0:
			telemetry.text+=" | "+l("Shifting")
		if assembly.energy.has_electric():
			telemetry.text += " | " + l("Energy") + " %d%%" % roundi(assembly.energy.storage_ratio() * 100.0)
		if not assembly.actuators().is_empty():
			telemetry.text += " | " + assembly.actuator_summary()
		if assembly.automation.configured:
			telemetry.text += " | " + l("Automation") + ": " + l("ON" if assembly.automation.enabled else "OFF") + " | CH %d: %.2f" % [manual_channel, assembly.automation.read(manual_channel)]
			if assembly.automation.drive_enabled:
				telemetry.text += " | " + l("Auto drive")
		if not assembly.switch_ids().is_empty():
			telemetry.text += " | " + l("Switch") + " " + assembly.switch_summary()
		var surface: String = vehicle.get_meta("surface","")
		if not surface.is_empty():
			telemetry.text += " | " + l(Surface.profile(surface)["name"])

func _input(event: InputEvent) -> void:
	if not driving or not drive_controls_permitted():
		return
	if event is InputEventScreenTouch:
		if not event.pressed:
			touches.erase(event.index)
			touch_contacts.erase(event.index)
		else:
			track_touch(event.index, event.position)
			if touches.has(event.index):
				touch_contacts[event.index]=true
			else:
				touch_contacts.erase(event.index)
	elif event is InputEventScreenDrag and touch_contacts.has(event.index):
		track_touch(event.index, event.position)

func track_touch(index: int, point: Vector2) -> void:
	touches.erase(index)
	for id in drive_buttons:
		var control: Button = drive_buttons[id]
		if control.get_global_rect().has_point(point):
			touches[index] = id
			break

func _exit_tree()->void:
	abort_native_abba("session closed")
	clear_native_preview()

func _notification(what: int) -> void:
	if what in [NOTIFICATION_APPLICATION_FOCUS_OUT,NOTIFICATION_APPLICATION_FOCUS_IN,NOTIFICATION_APPLICATION_PAUSED,NOTIFICATION_APPLICATION_RESUMED] and is_node_ready():
		trace.event("lifecycle",{"notification":what})
		trace.reset_window()
	if what==NOTIFICATION_APPLICATION_FOCUS_OUT:
		drive_focused=false
	elif what==NOTIFICATION_APPLICATION_FOCUS_IN:
		drive_focused=true
	elif what==NOTIFICATION_APPLICATION_PAUSED:
		drive_paused=true
		clear_native_preview()
		if is_instance_valid(native_pose_bridge.sink):
			native_pose_bridge.sink.call("stop_preview")
	elif what==NOTIFICATION_APPLICATION_RESUMED:
		drive_paused=false
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT or what == NOTIFICATION_APPLICATION_PAUSED:
		abort_native_abba("application interrupted")
		drive_input.require_release()
		# Immediately attempt a neutral packet; the host timeout is still the fallback.
		if network_driving and is_instance_valid(network):
			network.submit_input(0.0,0.0,true,0.05,false)
		quality.reset_samples()
		if device_report.active:
			device_report.cancel()
		if OS.has_feature("mobile") and is_node_ready() and user_library_allowed():
			recovery.flush(model)
		reset_drive_contacts()
		editor_touches.clear()
		editor_origins.clear()
		gesture_used = false

func delete_part() -> void:
	if shared_editing:
		submit_shared_part("remove")
		return
	var before: Dictionary = model.encode()
	if Commands.remove(model, cursor, symmetry):
		history.record(before, model.encode())
		redraw()

func replace_design(starter: bool) -> void:
	var before: Dictionary = model.encode()
	if starter:
		model.starter()
	else:
		model.clear()
	history.record(before, model.encode())
	redraw()

func undo_edit() -> void:
	if history.undo(model):
		redraw()

func redo_edit() -> void:
	if history.redo(model):
		redraw()

func copy_part() -> void:
	if not model.has_cell(cursor):
		return
	var data: Dictionary = model.parts[model.anchor_at(cursor)]
	kind = data["kind"]
	yaw = data["yaw"]
	update_status()

func update_ghost() -> void:
	if driving or not is_instance_valid(world) or not is_instance_valid(cursor_node):
		return
	var allowed: bool = Commands.can_place(model, cursor, kind, symmetry, yaw)
	var cursor_mat: StandardMaterial3D = cursor_node.material_override
	var orientation := Orientation.basis(yaw)
	var mesh: BoxMesh = cursor_node.mesh
	mesh.size = Vector3(Catalog.size_of(kind)) + Vector3.ONE * 0.02
	cursor_node.transform = Transform3D(orientation, Vector3(cursor) + orientation * Catalog.local_center(kind))
	cursor_mat.albedo_color = Color(0.25, 0.9, 0.55, 0.24) if allowed else Color(0.95, 0.32, 0.22, 0.32)
	mirror_cursor.visible = symmetry and cursor.x != 0
	var mirrored_orientation := Orientation.basis(Orientation.mirrored(yaw))
	var mirror_mesh: BoxMesh = mirror_cursor.mesh
	mirror_mesh.size = mesh.size
	mirror_cursor.transform = Transform3D(mirrored_orientation, Vector3(-cursor.x, cursor.y, cursor.z) + mirrored_orientation * Catalog.local_center(kind))
	var mirror_mat: StandardMaterial3D = mirror_cursor.material_override
	mirror_mat.albedo_color = cursor_mat.albedo_color
	if ghost_key != kind or not is_instance_valid(ghost):
		if is_instance_valid(ghost):
			world.remove_child(ghost)
			ghost.queue_free()
		ghost = Visuals.part(kind)
		for child in ghost.get_children():
			if child is MeshInstance3D:
				var mat: StandardMaterial3D = child.material_override.duplicate()
				mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
				var color := mat.albedo_color
				color.a = 0.48
				mat.albedo_color = color
				child.material_override = mat
				child.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		world.add_child(ghost)
		ghost_key = kind
	ghost.visible = allowed
	ghost.position = Vector3(cursor)
	ghost.basis = Orientation.basis(yaw)

func select_at(point: Vector2) -> void:
	var origin := camera.project_ray_origin(point)
	var direction := camera.project_ray_normal(point)
	var hit: Variant = Plane(Vector3.UP, float(cursor.y)).intersects_ray(origin, direction)
	if hit is Vector3:
		var cell := Vector3i(roundi(hit.x), cursor.y, roundi(hit.z))
		if Blueprint.in_bounds(cell):
			cursor = cell
			cursor_node.position = Vector3(cursor)
			update_status()

func orbit_by(relative: Vector2) -> void:
	orbit -= relative.x * 0.008 * settings.sensitivity
	pitch = clampf(pitch + relative.y * 0.007 * settings.sensitivity, 0.12, 1.38)
	update_editor_camera()

func _unhandled_input(event: InputEvent) -> void:
	if driving or not is_instance_valid(cursor_node):
		return
	if event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT and not OS.has_feature("mobile"):
			select_at(event.position)
		elif event.button_index == MOUSE_BUTTON_WHEEL_UP:
			zoom = maxf(5.0, zoom - 1.0)
			update_editor_camera()
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			zoom = minf(30.0, zoom + 1.0)
			update_editor_camera()
	elif event is InputEventMouseMotion and event.button_mask & MOUSE_BUTTON_MASK_RIGHT:
		orbit_by(event.relative)
	elif event is InputEventScreenTouch:
		if event.pressed:
			if editor_touches.is_empty():
				gesture_used = false
			editor_touches[event.index] = event.position
			editor_origins[event.index] = event.position
			if editor_touches.size() > 1:
				gesture_used = true
		elif editor_touches.has(event.index):
			if not gesture_used and editor_touches.size() == 1 and event.position.distance_to(editor_origins[event.index]) < 12:
				select_at(event.position)
			editor_touches.erase(event.index)
			editor_origins.erase(event.index)
	elif event is InputEventScreenDrag and editor_touches.has(event.index):
		var old: Vector2 = editor_touches[event.index]
		editor_touches[event.index] = event.position
		if editor_touches.size() == 1:
			if gesture_used or event.position.distance_to(editor_origins[event.index]) > 12:
				gesture_used = true
				orbit_by(event.position - old)
		elif editor_touches.size() == 2:
			var other_index: int = editor_touches.keys()[0] if editor_touches.keys()[0] != event.index else editor_touches.keys()[1]
			var other: Vector2 = editor_touches[other_index]
			var previous := old.distance_to(other)
			var current: float = event.position.distance_to(other)
			if previous > 8 and current > 8:
				zoom = clampf(zoom * previous / current, 5, 30)
				update_editor_camera()

func l(key: String) -> String:
	return Locale.text(key, settings.locale)

func persist_settings() -> void:
	update_status()
	if not settings.save_settings():
		status.text = l("Settings save failed.")

func cycle_slot() -> void:
	slot = (slot + 1) % 3
	settings.slot = slot
	persist_settings()

func toggle_fps() -> void:
	var rates: Array[int]=[30,60,90,120]
	settings.fps=rates[(rates.find(settings.fps)+1)%rates.size()]
	configure_quality()
	persist_settings()

func toggle_shadows() -> void:
	settings.shadows = not settings.shadows
	configure_quality()
	persist_settings()

func toggle_language() -> void:
	settings.locale = "ru" if settings.locale == "en" else "en"
	show_editor()
	persist_settings()

func toggle_extras() -> void:
	select_editor_tab("parts" if editor_tab=="tools" else "tools")

func cycle_sensitivity() -> void:
	settings.sensitivity = 0.5 if settings.sensitivity >= 2.0 else settings.sensitivity + 0.5
	persist_settings()
	status.text = l("Sensitivity") + ": " + str(settings.sensitivity)

func cycle_buttons() -> void:
	settings.button_size = 0.8 if settings.button_size >= 1.19 else settings.button_size + 0.2
	persist_settings()
	status.text = l("Buttons") + ": " + str(snappedf(settings.button_size, 0.1))

func begin_group() -> void:
	group_anchor = cursor
	group_active = true
	status.text = l("Group start set.")

func copy_group() -> void:
	if not group_active:
		status.text = l("No group copied.")
		return
	var count: int = clipboard.copy_box(model, group_anchor, cursor)
	group_active = false
	status.text = l("Group copied: %d") % count

func paste_group() -> void:
	for entry in clipboard.entries:
		if not Career.available(entry["kind"],career_results.total_stars(),settings.career):
			status.text = l("Locked part: %s") % l(Catalog.TYPES[entry["kind"]]["name"])
			return
	if clipboard.entries.is_empty():
		status.text = l("No group copied.")
		return
	var before: Dictionary = model.encode()
	if clipboard.paste(model, cursor):
		history.record(before, model.encode())
		redraw()
	else:
		status.text = l("Group paste blocked.")

func export_design() -> void:
	if tutorial.active():
		status.text = l("Lesson designs are temporary.")
		return
	if Store.export_blueprint(model):
		status.text = l("Exported to %s") % Store.EXCHANGE
	else:
		status.text = l("Save failed.")

func import_design() -> void:
	if tutorial.active():
		status.text = l("Lesson designs are temporary.")
		return
	var before: Dictionary = model.encode()
	if Store.import_blueprint(model):
		history.record(before, model.encode())
		redraw()
		status.text = l("Blueprint loaded.")
	else:
		status.text = l("Import failed.")

func trailer_demo() -> void:
	load_template("trailer")

func toggle_hitch() -> void:
	if is_instance_valid(assembly):
		status.text = l("Hitch changed.") if assembly.toggle_hitch() else l("Hitch unavailable: align and stop.")

func battle_demo() -> void:
	load_template("battle")

func reload_weapons() -> void:
	if is_instance_valid(battle):
		battle.reload(weapon_group)
	elif is_instance_valid(challenge) and is_instance_valid(challenge.range_weapons):
		challenge.range_weapons.reload_all(assembly,weapon_group)

func change_catalog(direction: int) -> void:
	var pages := ceili(float(Catalog.TYPES.size()) / PAGE_SIZE)
	catalog_page = posmod(catalog_page + direction, pages)
	fill_catalog()

func toggle_power() -> void:
	if is_instance_valid(assembly):
		assembly.energy.toggle_switches()
		status.text = l("Power switch") + ": " + l("ON" if assembly.energy.enabled else "OFF")

func electric_demo() -> void:
	load_template("electric")

func lift_demo() -> void:
	load_template("lift")

func freight_demo() -> void:
	load_template("freight")

func edit_logic() -> void:
	if not model.has_cell(cursor):
		status.text = l("Select a logic component.")
		return
	var cell: Vector3i = model.anchor_at(cursor)
	var part: Dictionary = model.parts[cell]
	if not LogicConfig.supported(part["kind"]):
		status.text = l("Select a logic component.")
		return
	var config: Dictionary = part.get("logic", LogicConfig.defaults())
	var edit_revision: int = network.build_revision
	var edit_token: int = network.build_token
	var was_shared := shared_editing
	var part_id: int = part["id"]
	var dialog := ConfirmationDialog.new()
	dialog.title = l("Logic settings") + " — " + l(Catalog.TYPES[part["kind"]]["name"])
	var form := VBoxContainer.new()
	dialog.add_child(form)
	var controls: Dictionary = {}
	for key in ["a", "b", "out", "threshold"]:
		var label := Label.new()
		var labels := {"a":"Input A / control channel", "b":"Input B", "out":"Output channel", "threshold":"Threshold / timer fraction"}
		if part["kind"] == "cab":
			labels["a"] = "Throttle channel"
			labels["b"] = "Brake channel"
		elif part["kind"] in ["gripper","winch"]:
			labels["a"] = "Attachment channel"
			labels["b"] = "Cable length channel"
		label.text = l(labels[key])
		form.add_child(label)
		var spin := SpinBox.new()
		spin.min_value = 0
		spin.max_value = 1 if key == "threshold" else LogicConfig.CHANNELS
		spin.step = 0.05 if key == "threshold" else 1
		spin.value = config[key]
		spin.custom_minimum_size = Vector2(320, 40)
		form.add_child(spin)
		controls[key] = spin
	var hint := Label.new()
	hint.text = l("Channel 0: disconnected. Timer: fraction × 10 s.")
	form.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(func():
		var before: Dictionary = model.encode()
		var updated := {"a": int(controls["a"].value), "b": int(controls["b"].value), "out": int(controls["out"].value), "threshold": controls["threshold"].value}
		if was_shared:
			if shared_editing and network.build_token==edit_token:
				network.submit_build({"type":"logic","cell":[cell.x,cell.y,cell.z],"part":part_id,"config":updated},edit_revision)
		elif not shared_editing and model.configure_logic(cell, updated):
			history.record(before, model.encode())
			redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(480, 390))

func logic_demo() -> void:
	load_template("logic")

func show_logic_board() -> void:
	var dialog := AcceptDialog.new()
	dialog.title = l("Logic board")
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(900, 470)
	dialog.add_child(scroll)
	var contents := VBoxContainer.new()
	contents.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(contents)
	var header := Label.new()
	header.text = l("Outputs → channel → inputs. Tap a part to edit.")
	contents.add_child(header)
	for data in LogicBoard.build(model):
		var line := HBoxContainer.new()
		contents.add_child(line)
		var sources := VBoxContainer.new()
		sources.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		line.add_child(sources)
		var channel := Label.new()
		channel.text = "→ CH %02d →" % data["channel"]
		channel.custom_minimum_size.x = 130
		channel.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		line.add_child(channel)
		var sinks := VBoxContainer.new()
		sinks.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		line.add_child(sinks)
		for group in [[sources,data["sources"]],[sinks,data["sinks"]]]:
			var column: VBoxContainer = group[0]
			if group[1].is_empty():
				var empty := Label.new()
				empty.text = "—"
				column.add_child(empty)
			for item in group[1]:
				var part_button := Button.new()
				part_button.text = "%s #%d · %s" % [l(Catalog.TYPES[item["kind"]]["name"]), item["id"], item["port"]]
				part_button.custom_minimum_size.y = 42
				var cell: Vector3i = item["cell"]
				part_button.pressed.connect(func():
					dialog.hide()
					dialog.queue_free()
					cursor = cell
					update_status()
					update_editor_camera()
					edit_logic()
				)
				column.add_child(part_button)
		contents.add_child(HSeparator.new())
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(960, 560))

func brake_demo() -> void:
	load_template("brake")

func mode_summary() -> String:
	if is_instance_valid(race):
		return race.summary()
	if is_instance_valid(track_run):
		return track_run.summary()
	if is_instance_valid(logistics):
		return logistics.summary()
	if is_instance_valid(battle):
		return battle.summary()+weapon_status(battle.weapons)
	return challenge.summary()+weapon_status(challenge.range_weapons)

func select_track_dialog() -> void:
	var dialog := AcceptDialog.new()
	dialog.title = l("Trials / races")
	var contents := VBoxContainer.new()
	contents.custom_minimum_size = Vector2(650,460)
	dialog.add_child(contents)
	var total := Label.new()
	var records = career_results if settings.career else results
	total.text = l("Career medals: %d/%d" if settings.career else "Creative medals: %d/%d") % [records.total_stars(), (Tracks.TRACKS.size()+Missions.SPECS.size())*3]
	if settings.career:
		total.text += " | " + l("Parts: %d/%d") % [Career.unlocked_count(records.total_stars()), Catalog.TYPES.size()]
	contents.add_child(total)
	var scroll:=ScrollContainer.new()
	scroll.size_flags_vertical=Control.SIZE_EXPAND_FILL
	contents.add_child(scroll)
	var track_list:=VBoxContainer.new()
	track_list.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	scroll.add_child(track_list)
	for id in Tracks.TRACKS:
		var spec: Dictionary = Tracks.TRACKS[id]
		var line := HBoxContainer.new()
		track_list.add_child(line)
		var choice := Button.new()
		choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var saved: Dictionary = records.records.get(id,{})
		var detail := l("No record") if saved.is_empty() else "%.2f s · %s · %d" % [saved["best"],"★".repeat(saved["stars"]),saved["count"]]
		choice.text = l(spec["name"]) + " — " + l("Time trial" if spec["mode"] == "race" else "Engineering trial") + "\n" + detail
		if settings.career and records.total_stars() < Career.track_requirement(id):
			choice.disabled = true
			choice.text += " ★%d" % Career.track_requirement(id)
		if spec.has("description"):
			choice.text+="\n"+l(spec["description"])
		choice.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
		choice.custom_minimum_size.y = 96 if spec.has("description") else 70
		var track: String = id
		choice.pressed.connect(func():
			selected_mode = "track"
			selected_track = track
			dialog.hide()
			dialog.queue_free()
			update_status()
			status.text += " | " + l(Tracks.TRACKS[track]["name"])
		)
		line.add_child(choice)
		if spec["mode"] == "race":
			var compete := Button.new()
			compete.text = l("AI race")
			compete.disabled = choice.disabled
			compete.pressed.connect(func():
				selected_mode = "race"
				selected_track = track
				dialog.hide()
				dialog.queue_free()
				update_status()
			)
			line.add_child(compete)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(720,550))

func toggle_career() -> void:
	if tutorial.active():
		return
	settings.career = not settings.career
	selected_mode = "sandbox"
	if not Career.available(kind,career_results.total_stars(),settings.career):
		kind = "block"
	show_editor()
	persist_settings()

func convoy_demo() -> void:
	load_template("convoy")

func convoy_integrity() -> float:
	var value := 1.0
	for load in logistics.loads:
		value = minf(value,float(load.integrity)/100.0)
	return value

func record_mission(id: String, time: float, condition: float, place: int = 0) -> void:
	if tutorial.active() or mission_recorded:
		return
	mission_recorded = true
	var records = career_results if settings.career else results
	var path: String = Career.PATH if settings.career else Results.PATH
	if records.submit_mission(id,maxf(time,0.001),condition,place):
		if not records.save_results(path):
			status.text = l("Results save failed.")

func show_results() -> void:
	var dialog := AcceptDialog.new()
	dialog.title = l("Results")
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size = Vector2(760,460)
	dialog.add_child(scroll)
	var list := VBoxContainer.new()
	list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	var records = career_results if settings.career else results
	var specs: Dictionary = Tracks.TRACKS.duplicate()
	specs.merge(Missions.SPECS)
	var header := Label.new()
	header.text = l("Career" if settings.career else "Creative")+" | ★ %d/%d" % [records.total_stars(),specs.size()*3]
	list.add_child(header)
	for id in specs:
		var label := Label.new()
		var saved: Dictionary = records.records.get(id,{})
		label.text = l(specs[id]["name"])+" — "+(l("No record") if saved.is_empty() else "%.2f s | %s | %d" % [saved["best"],"★".repeat(saved["stars"]),saved["count"]])
		label.custom_minimum_size.y = 36
		list.add_child(label)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(800,530))

func update_audio_feedback() -> void:
	var run: Node3D = race.player_run if is_instance_valid(race) else track_run
	if not is_instance_valid(run):
		run = logistics if is_instance_valid(logistics) else (battle if is_instance_valid(battle) else challenge)
	if not is_instance_valid(run):
		return
	var progress: int = -1
	if "index" in run:
		progress = int(run.index)
	elif "checkpoint_index" in run:
		progress = int(run.checkpoint_index)
	if progress > audio_progress and audio_progress >= 0 and not is_instance_valid(logistics):
		audio.event("checkpoint",vehicle.global_position,0.7)
	audio_progress = progress
	var outcome := "finish" if run.get("finished")==true else ("fail" if run.get("failed")==true else "")
	if not outcome.is_empty() and audio_outcome.is_empty():
		audio.event(outcome,vehicle.global_position,1.0)
	audio_outcome = outcome

func show_audio_settings() -> void:
	if native_abba.active:
		return
	var dialog := AcceptDialog.new()
	dialog.title = l("Audio")
	var contents := VBoxContainer.new()
	contents.custom_minimum_size = Vector2(440,260)
	dialog.add_child(contents)
	for field in [["master_volume","Master volume"],["engine_volume","Engine volume"],["effects_volume","Effects volume"]]:
		var key: String = field[0]
		var label := Label.new()
		label.text = l(field[1])+" %d%%" % roundi(float(settings.get(key))*100)
		contents.add_child(label)
		var slider := HSlider.new()
		slider.min_value = 0
		slider.max_value = 1
		slider.step = 0.05
		slider.value = settings.get(key)
		slider.custom_minimum_size.y = 42
		slider.value_changed.connect(func(value: float):
			settings.set(key,value)
			label.text = l(field[1])+" %d%%" % roundi(value*100)
			audio.configure(settings)
		)
		contents.add_child(slider)
	var mute := CheckButton.new()
	mute.text = l("Mute")
	mute.button_pressed = settings.audio_muted
	mute.toggled.connect(func(value: bool):
		settings.audio_muted = value
		audio.configure(settings)
	)
	contents.add_child(mute)
	add_child(dialog)
	dialog.confirmed.connect(func(): persist_settings(); dialog.queue_free())
	dialog.canceled.connect(func(): persist_settings(); dialog.queue_free())
	dialog.popup_centered(Vector2i(480,340))

func show_lessons() -> void:
	var dialog := AcceptDialog.new()
	dialog.title = l("Lessons")
	var contents := VBoxContainer.new()
	contents.custom_minimum_size = Vector2(550,340)
	dialog.add_child(contents)
	for i in range(Tutorial.LESSONS.size()):
		var data: Dictionary = Tutorial.LESSONS[i]
		var item := Button.new()
		item.text = ("%s  " % ("✓" if tutorial.completed.has(data["id"]) else str(i+1)))+l(data["title"])
		item.custom_minimum_size.y = 48
		var index := i
		item.pressed.connect(func():
			dialog.hide()
			dialog.queue_free()
			begin_lesson(index)
		)
		contents.add_child(item)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(600,420))

func begin_lesson(index: int) -> void:
	if OS.has_feature("mobile") and user_library_allowed():
		recovery.flush(model)
	if network.state!="Offline":
		network.close_room()
	if index<0 or index>=Tutorial.LESSONS.size():
		return
	if not tutorial.active():
		tutorial_backup = {"model":model,"history":history,"cursor":cursor,"kind":kind,"yaw":yaw,"mode":selected_mode,"track":selected_track,"symmetry":symmetry,"catalog":catalog_page,"group":group_active,"anchor":group_anchor,"clipboard":clipboard,"channel":manual_channel}
	model = Blueprint.new()
	history = History.new()
	clipboard = Clipboard.new()
	group_active = false
	symmetry = false
	manual_channel = 1
	tutorial.prepare(model,index)
	var data: Dictionary = Tutorial.LESSONS[index]
	cursor = data["cell"]
	kind = data["kind"]
	yaw = 0
	catalog_page = Catalog.TYPES.keys().find(kind)/PAGE_SIZE
	editor_tab="parts"
	selected_mode = tutorial.mode()
	show_editor()

func exit_lesson() -> void:
	if not tutorial.active():
		return
	tutorial.lesson = -1
	model = tutorial_backup["model"]
	history = tutorial_backup["history"]
	cursor = tutorial_backup["cursor"]
	kind = tutorial_backup["kind"]
	yaw = tutorial_backup["yaw"]
	selected_mode = tutorial_backup["mode"]
	selected_track = tutorial_backup["track"]
	symmetry = tutorial_backup["symmetry"]
	catalog_page = tutorial_backup["catalog"]
	group_active = tutorial_backup["group"]
	group_anchor = tutorial_backup["anchor"]
	clipboard = tutorial_backup["clipboard"]
	manual_channel = tutorial_backup["channel"]
	tutorial_backup.clear()
	show_editor()

func add_tutorial_bar() -> void:
	tutorial_hint = null
	if not tutorial.active():
		return
	var controls := row()
	button(controls,"Exit lesson",exit_lesson)
	button(controls,"Restart lesson",func(): begin_lesson(tutorial.lesson))
	button(controls,"Next lesson",func(): begin_lesson((tutorial.lesson+1)%Tutorial.LESSONS.size()))
	tutorial_hint = Label.new()
	tutorial_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	tutorial_hint.add_theme_font_size_override("font_size",18)
	panel.add_child(tutorial_hint)
	refresh_tutorial_hint()

func refresh_tutorial_hint() -> void:
	if not tutorial.active() or not is_instance_valid(tutorial_hint):
		return
	var data: Dictionary = Tutorial.LESSONS[tutorial.lesson]
	var message: String = l("Lesson complete.") if tutorial.passed else l(data["drive"] if driving else data["build"])
	if not driving and not tutorial.passed and tutorial.build_ready(model):
		message = l("Construction ready. Press Test.")
	if driving and tutorial.lesson == 2 and tutorial.stage == 0:
		message = l("Turn Power switch off and hold Gas to verify power loss.")
	tutorial_hint.text = "%d/%d · %s: %s" % [tutorial.lesson+1,Tutorial.LESSONS.size(),l(data["title"]),message]

func show_network_dialog() -> void:
	if tutorial.active() or driving:
		return
	var dialog := AcceptDialog.new()
	dialog.title = l("Multiplayer")
	network_dialog = dialog
	var contents := VBoxContainer.new()
	contents.custom_minimum_size = Vector2(620,400)
	dialog.add_child(contents)
	var description := Label.new()
	description.text = l("Share compact vehicles, then the host starts network driving.")
	description.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(description)
	var display_name := LineEdit.new()
	display_name.placeholder_text = l("Player name")
	display_name.max_length = 24
	display_name.text = network.local_name
	contents.add_child(display_name)
	var address := LineEdit.new()
	address.placeholder_text = l("Host IP")
	address.text = "127.0.0.1"
	address.max_length = 64
	contents.add_child(address)
	var port := SpinBox.new()
	port.min_value = 1024
	port.max_value = 65535
	port.value = NetworkProtocol.DEFAULT_PORT
	contents.add_child(port)
	var actions := HBoxContainer.new()
	contents.add_child(actions)
	button(actions,"Host",func(): network.host(int(port.value),display_name.text))
	button(actions,"Join",func(): network.join(address.text.strip_edges(),int(port.value),display_name.text))
	button(actions,"Disconnect",func(): network.close_room(); refresh_lan_dialog())
	var lan := HBoxContainer.new()
	contents.add_child(lan)
	button(lan,"Find LAN rooms",func(): network.search_lan())
	lan_rooms = OptionButton.new()
	lan_rooms.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	lan.add_child(lan_rooms)
	button(lan,"Join selected",func():
		if lan_rooms.selected<0:
			return
		var key: String = lan_rooms.get_item_metadata(lan_rooms.selected)
		var entry: Dictionary = network.discovery.rooms.get(key,{})
		if not entry.is_empty() and not entry["busy"] and entry["players"]<NetworkProtocol.MAX_PLAYERS:
			address.text = entry["address"]
			port.value = entry["port"]
			network.join(entry["address"],entry["port"],display_name.text)
	)
	lan_status = Label.new()
	contents.add_child(lan_status)
	network_status = Label.new()
	network_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(network_status)
	network_players = OptionButton.new()
	network_players.custom_minimum_size.y = 48
	contents.add_child(network_players)
	var sharing := HBoxContainer.new()
	contents.add_child(sharing)
	button(sharing,"Share blueprint",func(): network.publish(model))
	button(sharing,"Copy selected blueprint",func():
		if network_players.selected<0:
			return
		var id := network_players.get_selected_id()
		var payload: Dictionary = network.shared_design(id)
		if payload.is_empty():
			network_status.text = l("No shared blueprint.")
			return
		var before: Dictionary = model.encode()
		if model.decode(payload):
			history.record(before,model.encode())
			redraw()
			network_status.text = l("Blueprint loaded.")
	)
	var play := HBoxContainer.new()
	contents.add_child(play)
	button(play,"Start network drive",func(): network.start_drive())
	button(play,"Start shared build",func(): network.start_build(model))
	var competitions := HBoxContainer.new()
	contents.add_child(competitions)
	button(competitions,"Circuit race",func(): network.start_drive("circuit"))
	button(competitions,"Sprint race",func(): network.start_drive("sprint"))
	button(competitions,"Network records",show_network_records)
	var combat_modes := HBoxContainer.new()
	contents.add_child(combat_modes)
	button(combat_modes,"PvP",func(): network.start_drive("pvp"))
	button(combat_modes,"Team battle",func(): network.start_drive("teams"))
	button(combat_modes,"Capture points",func(): network.start_drive("capture"))
	button(combat_modes,"Co-op freight",func(): network.start_drive("coop_freight"))
	var hint := Label.new()
	var addresses: PackedStringArray = []
	for ip in IP.get_local_addresses():
		if ip.is_valid_ip_address() and not ip.contains(":") and not ip.begins_with("127."):
			addresses.append(ip)
	hint.text = l("Local IP: %s") % (", ".join(addresses) if not addresses.is_empty() else "—")
	hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	refresh_network_dialog()
	refresh_lan_dialog()
	dialog.popup_centered(Vector2i(760,600))

func refresh_network_dialog() -> void:
	if not is_instance_valid(network_status) or not is_instance_valid(network_players):
		return
	refresh_lan_dialog()
	network_status.text = l(network.state)+" | %d/%d" % [network.players.size(),NetworkProtocol.MAX_PLAYERS]
	if not network.error_text.is_empty():
		network_status.text += " | "+l(network.error_text)
	var selected_id := network_players.get_selected_id() if network_players.selected>=0 else -1
	network_players.clear()
	for id in network.players:
		var entry: Dictionary = network.players[id]
		network_players.add_item("%s #%d · r%d" % [entry["name"],id,entry["revision"]],id)
		if id == selected_id:
			network_players.select(network_players.item_count-1)

func network_drive_changed() -> void:
	if is_instance_valid(network.drive):
		if network_driving:
			return
		if is_instance_valid(network_dialog):
			network_dialog.hide()
			network_dialog.queue_free()
		network_driving = true
		network_hud_elapsed=1.0
		driving = true
		clear_mode()
		status.text = l("Network sandbox") if network.drive.mode=="sandbox" else (l("Network battle") if is_instance_valid(network.drive.battle) else l("Network race"))
		var top := row()
		button(top,"Graphics",show_graphics_settings)
		button(top,"Device report",show_device_report)
		button(top,"Copy log",copy_full_log)
		button(top,"Touch controls",show_touch_settings)
		button(top,"Gamepad settings",show_gamepad_settings)
		if network.drive.transmission_modes.get(network.local_id(),"direct")=="manual":
			button(top,"Gear -",func(): network.submit_action("gear_down"))
			button(top,"Gear +",func(): network.submit_action("gear_up"))
		button(top,"Leave drive",func():
			if network.state=="Hosting":
				network.stop_drive()
			else:
				network.close_room()
		)
		telemetry = Label.new()
		telemetry.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
		panel.add_child(telemetry)
		if is_instance_valid(network.drive.race):
			button(top,"Standings",show_network_standings)
		if is_instance_valid(network.drive.battle):
			button(top,"Reload",func(): network.submit_action("reload"))
			button(top,"Weapon group",func(): network.submit_action("weapon_group"))
		var mechanisms := row()
		for item in [["Hitch","hitch"],["Mechanism","select"],["Move -","down"],["Move +","up"],["Power switch","power"],["Select switch","switch_select"],["Toggle switch","switch_toggle"],["Signal","signal"]]:
			var command: String = item[1]
			button(mechanisms,item[0],func(): network.submit_action(command))
		if is_instance_valid(network.drive.freight):
			var cargo_controls := row()
			for item in [["Cargo","cargo"],["Select tool","tool"],["Attach / release","attach"],["Secure","secure"],["Reel -","reel_in"],["Reel +","reel_out"]]:
				var command: String=item[1]
				button(cargo_controls,item[0],func(): network.submit_action(command))
		var inputs := [["left","LEFT"],["right","RIGHT"],["reverse","REVERSE"],["brake","BRAKE"],["gas","GAS"]]
		if is_instance_valid(network.drive.battle):
			inputs.append(["fire","FIRE"])
		create_drive_controls(inputs)
	elif network_driving:
		network_driving = false
		show_editor()
		status.text = l("Network drive ended.")

func update_network_camera(delta: float) -> void:
	if not is_instance_valid(network.drive):
		return
	var id: int = network.local_id()
	var body: Node3D = network.drive.body_for(id)
	if not is_instance_valid(body):
		return
	var forward := body.global_basis.z
	forward.y = 0
	if forward.length_squared()<0.01:
		forward = Vector3.BACK
	var target := body.global_position+Vector3.UP
	camera.position = camera.position.lerp(target-forward.normalized()*9+Vector3.UP*4,1.0-exp(-6.0*delta))
	camera.look_at(target)
	network_hud_elapsed+=delta
	if network_hud_elapsed<0.2:
		return
	network_hud_elapsed=0.0
	telemetry.text = l("Players %d | %.1f km/h | Integrity %d%%") % [network.drive.cars.size(),float(network.drive.speeds.get(id,0))*3.6,roundi(float(network.drive.integrity.get(id,1))*100)]
	if is_instance_valid(network.drive.race):
		status.text=l("Network race")+" | "+network.drive.race.summary(settings.locale)
	if is_instance_valid(network.drive.battle):
		status.text=l("Capture points" if network.drive.mode=="capture" else "Network battle")+" | "+network.drive.battle.summary(id,settings.locale)
	if is_instance_valid(network.drive.freight):
		status.text=l("Co-op freight")+" | "+network.drive.freight.summary(id,settings.locale)
	var links: Array = network.drive.link_states.get(id,[])
	var intact := 0
	for link in links:
		if not link["broken"]:
			intact += 1
	if not links.is_empty():
		telemetry.text += " | "+l("Links %d/%d") % [intact,links.size()]
	if network.state=="Joined":
		var buffer = network.drive.buffer
		var ping_text := "—" if network.rtt_ms<0 else str(roundi(network.rtt_ms))
		telemetry.text += " | "+l("RTT %s ms · jitter %.0f ms · missed %.1f%%") % [ping_text,buffer.jitter,buffer.loss_percent()]
	telemetry.text += " | "+l("Snapshot %d B")%network.snapshot_bytes
	telemetry.text += " | "+gear_label(network.drive.transmission_modes.get(id,"direct"),int(network.drive.gears.get(id,5)))

func refresh_lan_dialog() -> void:
	if not is_instance_valid(lan_rooms) or not is_instance_valid(lan_status):
		return
	var selected: String = "" if lan_rooms.selected<0 else str(lan_rooms.get_item_metadata(lan_rooms.selected))
	lan_rooms.clear()
	for key in network.discovery.rooms:
		var entry: Dictionary = network.discovery.rooms[key]
		lan_rooms.add_item("%s · %s · %d/%d" % [entry["name"],key,entry["players"],NetworkProtocol.MAX_PLAYERS])
		var i := lan_rooms.item_count-1
		lan_rooms.set_item_metadata(i,key)
		lan_rooms.set_item_disabled(i,entry["busy"] or entry["players"]>=NetworkProtocol.MAX_PLAYERS)
		if key==selected:
			lan_rooms.select(i)
	lan_status.text = l("LAN discovery unavailable; direct IP still works.") if network.discovery_error else (l("Searching LAN…") if network.discovery.scanning else l("LAN rooms: %d") % network.discovery.rooms.size())

func submit_shared_part(type: String, extra: Dictionary = {}) -> void:
	if not model.has_cell(cursor):
		return
	var anchor: Vector3i = model.anchor_at(cursor)
	var op := {"type":type,"cell":[cursor.x,cursor.y,cursor.z],"part":model.parts[anchor]["id"],"mirror":symmetry}
	op.merge(extra,true)
	network.submit_build(op)

func shared_build_changed() -> void:
	if network.building():
		if not shared_editing:
			if OS.has_feature("mobile") and user_library_allowed():
				recovery.flush(model)
			if is_instance_valid(network_dialog):
				network_dialog.hide()
				network_dialog.queue_free()
			shared_workspace = {"model":model,"history":history,"cursor":cursor,"kind":kind,"yaw":yaw,"symmetry":symmetry,"catalog":catalog_page,"group":group_active}
			model = Blueprint.new()
			history = History.new()
			shared_editing = true
			editor_tab="parts"
			group_active = false
			symmetry = false
			shared_seen = network.build_revision
			model.decode(network.build_payload)
			show_editor()
		elif shared_seen!=network.build_revision:
			shared_seen = network.build_revision
			model.decode(network.build_payload)
			redraw()
		else:
			update_status()
	elif shared_editing:
		shared_editing = false
		shared_seen = -1
		model = shared_workspace["model"]
		history = shared_workspace["history"]
		cursor = shared_workspace["cursor"]
		kind = shared_workspace["kind"]
		yaw = shared_workspace["yaw"]
		symmetry = shared_workspace["symmetry"]
		catalog_page = shared_workspace["catalog"]
		group_active = shared_workspace["group"]
		shared_workspace.clear()
		show_editor()
		status.text = l("Shared build ended.")

func save_shared_copy() -> void:
	if shared_editing:
		status.text = l("Shared copy saved.") if Store.export_blueprint(model,SHARED_COPY) else l("Save failed.")

func load_shared_copy() -> void:
	if shared_editing or tutorial.active():
		return
	var before: Dictionary = model.encode()
	if Store.import_blueprint(model,SHARED_COPY):
		history.record(before,model.encode())
		redraw()
		status.text = l("Blueprint loaded.")
	else:
		status.text = l("No valid blueprint found.")

func show_network_standings() -> void:
	if not is_instance_valid(network.drive) or not is_instance_valid(network.drive.race):
		return
	var dialog := AcceptDialog.new()
	dialog.title=l("Standings")
	dialog.dialog_text=network.drive.race.standings(settings.locale)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(480,300))

func record_network_result(track: String, result: Dictionary, participants: int) -> void:
	if network_results.submit(track,result,participants):
		if not network_results.save_results():
			status.text = l("Results save failed.")

func record_network_mission(mode: String,result: Dictionary) -> void:
	if network_results.submit_mission(mode,result) and not network_results.save_results():
		status.text=l("Results save failed.")

func show_network_records() -> void:
	var dialog := AcceptDialog.new()
	dialog.title = l("Network records")
	var scroll := ScrollContainer.new()
	scroll.custom_minimum_size=Vector2(640,400)
	dialog.add_child(scroll)
	var contents := VBoxContainer.new()
	contents.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	scroll.add_child(contents)
	for id in ["circuit","sprint"]:
		var label := Label.new()
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		var record: Dictionary = network_results.records.get(id,{})
		label.text = l(Tracks.TRACKS[id]["name"])+" — "
		if record.is_empty():
			label.text += l("No record")
		else:
			label.text += l("Races %d | Finishes %d | Wins %d") % [record["attempts"],record["finished"],record["wins"]]
			if record["finished"]>0:
				label.text += "\n"+l("Best place %d | Best time %.2f s") % [record["place"],record["best"]]
		label.custom_minimum_size.y=80
		contents.add_child(label)
	for id in NetworkResults.MISSION_MODES:
		var label:=Label.new()
		label.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
		var entry: Dictionary=network_results.missions.get(id,{})
		label.text=l({"pvp":"PvP","teams":"Team battle","capture":"Capture points","coop_freight":"Co-op freight"}[id])+" — "
		if entry.is_empty():
			label.text+=l("No record")
		else:
			label.text+=l("Sessions %d | Wins %d | Losses %d | Draws %d")%[entry["attempts"],entry["wins"],entry["losses"],entry["draws"]]
			if entry["best"]>0:
				label.text+="\n"+l("Best win time %.2f s")%entry["best"]
			if id=="coop_freight" and entry["wins"]>0:
				label.text+=" | "+l("Best cargo integrity %d%%")%roundi(entry["integrity"])
		label.custom_minimum_size.y=70
		contents.add_child(label)
	var note := Label.new()
	note.text = l("Local records from completed host sessions; not a global leaderboard.")
	note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(note)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(700,500))

func configure_quality() -> void:
	abort_native_abba("graphics settings changed")
	if is_instance_valid(native_stream_owner):
		stop_native_stream()
	trace.reset_window()
	Engine.max_fps=settings.fps
	quality.configure(settings.graphics_profile,settings.fps,settings.shadows)
	trace.event("graphics",{"profile":settings.graphics_profile,"target_fps":settings.fps,"shadows":settings.shadows})
	if is_instance_valid(light_node):
		quality.apply(get_viewport(),light_node)
	if is_instance_valid(performance_label):
		performance_label.visible=settings.performance_hud
	if is_instance_valid(fps_label):
		fps_label.visible=settings.show_fps

func create_performance_hud() -> void:
	var layer:=CanvasLayer.new()
	layer.name="PerformanceHUD"
	layer.layer=2
	add_child(layer)
	performance_label=Label.new()
	layer.add_child(performance_label)
	performance_label.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT)
	performance_label.offset_left=-420
	performance_label.offset_right=-12
	performance_label.offset_top=-190
	performance_label.offset_bottom=-112
	performance_label.horizontal_alignment=HORIZONTAL_ALIGNMENT_RIGHT
	performance_label.add_theme_font_size_override("font_size",16)
	performance_label.add_theme_color_override("font_shadow_color",Color.BLACK)
	performance_label.add_theme_constant_override("shadow_offset_x",1)
	performance_label.add_theme_constant_override("shadow_offset_y",2)
	performance_label.mouse_filter=Control.MOUSE_FILTER_IGNORE
	performance_label.visible=settings.performance_hud
	fps_label=Label.new()
	fps_label.name="FPSCounter"
	layer.add_child(fps_label)
	fps_label.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	fps_label.offset_left=14
	fps_label.offset_right=180
	fps_label.offset_top=-150
	fps_label.offset_bottom=-112
	fps_label.add_theme_font_size_override("font_size",20)
	fps_label.add_theme_color_override("font_shadow_color",Color.BLACK)
	fps_label.add_theme_constant_override("shadow_offset_x",1)
	fps_label.add_theme_constant_override("shadow_offset_y",2)
	fps_label.mouse_filter=Control.MOUSE_FILTER_IGNORE
	fps_label.visible=settings.show_fps
	fps_label.text="%d FPS"%Engine.get_frames_per_second()

func update_performance(delta: float) -> void:
	if is_instance_valid(fps_label) and settings.show_fps:
		fps_elapsed+=delta
		if fps_elapsed>=0.25:
			fps_elapsed=0.0
			fps_label.text="%d FPS"%Engine.get_frames_per_second()
	if DisplayServer.get_name()!="headless" and (quality.profile=="auto" or settings.performance_hud) and quality.observe(delta):
		quality.apply(get_viewport(),light_node)
	if not is_instance_valid(performance_label) or not settings.performance_hud:
		return
	performance_elapsed+=delta
	if performance_elapsed<0.5:
		return
	performance_elapsed=0
	var data: Dictionary=quality.report()
	performance_label.text=l("Quality: %s · 3D %d%% · %.1f FPS")%[l(data["tier"]),roundi(data["scale"]*100),data["fps"]]
	performance_label.text+="\n"+l("Frame max %.1f ms | CPU %.2f / %.2f ms")%[data["worst_frame_ms"],data["process_ms"],data["physics_ms"]]
	performance_label.text+="\n"+l("Draws %d | Objects %d | Active bodies %d")%[data["draw_calls"],data["objects"],data["active_bodies"]]
	if network_driving and network.state=="Hosting":
		performance_label.text+="\n"+l("Host script %.2f ms | Snapshot peak %d B")%[network.physics_cost_us/1000.0,network.snapshot_peak_bytes]

func show_graphics_settings() -> void:
	if native_abba.active:
		return
	var dialog:=AcceptDialog.new()
	dialog.title=l("Graphics")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(580,310)
	dialog.add_child(contents)
	var profile_label:=Label.new()
	profile_label.text=l("Graphics profile")
	contents.add_child(profile_label)
	var profile:=OptionButton.new()
	profile.custom_minimum_size.y=50
	for key in Quality.PROFILES:
		profile.add_item(l(key))
	profile.select(Quality.PROFILES.find(settings.graphics_profile))
	contents.add_child(profile)
	var fps_heading:=Label.new()
	fps_heading.text=l("Target FPS")
	contents.add_child(fps_heading)
	var rate:=OptionButton.new()
	for target in [30,60,90,120]:
		rate.add_item("%d FPS"%target,target)
	rate.select([30,60,90,120].find(settings.fps))
	rate.custom_minimum_size.y=50
	contents.add_child(rate)
	var physics_heading:=Label.new()
	physics_heading.text=l("Physics rate (restart required)")
	contents.add_child(physics_heading)
	var physics_rate:=OptionButton.new()
	for hz in [60,120]:
		physics_rate.add_item("%d Hz"%hz,hz)
	physics_rate.select([60,120].find(settings.physics_hz))
	physics_rate.custom_minimum_size.y=50
	contents.add_child(physics_rate)
	physics_rate.item_selected.connect(func(index: int):
		settings.physics_hz=physics_rate.get_item_id(index)
	)
	var shadow:=CheckButton.new()
	shadow.text=l("Shadows")
	shadow.button_pressed=settings.shadows
	contents.add_child(shadow)
	var overlay:=CheckButton.new()
	overlay.text=l("Performance monitor")
	overlay.button_pressed=settings.performance_hud
	contents.add_child(overlay)
	var fps_toggle:=CheckButton.new()
	fps_toggle.text=l("Show FPS")
	fps_toggle.button_pressed=settings.show_fps
	contents.add_child(fps_toggle)
	fps_toggle.toggled.connect(func(value: bool):
		settings.show_fps=value
		if is_instance_valid(fps_label):
			fps_label.visible=value
			fps_label.text="%d FPS"%Engine.get_frames_per_second()
	)
	var hint:=Label.new()
	hint.text=l("Auto changes visual quality only. Physics rate changes require a restart. Performance readings are diagnostic, not GPU timings.")
	hint.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(hint)
	profile.item_selected.connect(func(index: int):
		settings.graphics_profile=Quality.PROFILES[index]
		configure_quality()
	)
	rate.item_selected.connect(func(index: int):
		settings.fps=rate.get_item_id(index)
		configure_quality()
	)
	shadow.toggled.connect(func(value: bool):
		settings.shadows=value
		configure_quality()
	)
	overlay.toggled.connect(func(value: bool):
		settings.performance_hud=value
		performance_label.visible=value
	)
	var save:=func():
		if not settings.save_settings():
			status.text=l("Settings save failed.")
		elif not driving:
			update_status()
		dialog.queue_free()
	add_child(dialog)
	dialog.confirmed.connect(save)
	dialog.canceled.connect(save)
	dialog.popup_centered(Vector2i(640,510))

func select_editor_tab(key: String) -> void:
	if not tab_buttons.has(key):
		return
	editor_tab=key
	for section in tab_rows:
		for control in tab_rows[section]:
			control.visible=section==key
	for section in tab_buttons:
		tab_buttons[section].set_pressed_no_signal(section==key)

func fill_catalog() -> void:
	if not is_instance_valid(catalog_bar):
		return
	for child in catalog_bar.get_children():
		catalog_bar.remove_child(child)
		child.queue_free()
	var keys: Array=Catalog.TYPES.keys()
	button(catalog_bar,"Part catalog",show_part_catalog)
	button(catalog_bar,"‹",func(): change_catalog(-1))
	var first:=catalog_page*PAGE_SIZE
	for index in range(first,mini(first+PAGE_SIZE,keys.size())):
		var part_id: String=keys[index]
		var available:=Career.available(part_id,career_results.total_stars(),settings.career and not tutorial.active() and not shared_editing)
		var item:=button(catalog_bar,Catalog.TYPES[part_id]["name"],func(): kind=part_id; update_status())
		if not available:
			item.text+=" ★%d"%Career.required(part_id)
			item.disabled=true
	button(catalog_bar,"›",func(): change_catalog(1))
	var page:=Label.new()
	page.text="%d/%d"%[catalog_page+1,ceili(float(keys.size())/PAGE_SIZE)]
	catalog_bar.add_child(page)

func create_drive_controls(inputs: Array) -> void:
	drive_control_root=Control.new()
	drive_control_root.name="DriveControls"
	drive_control_root.mouse_filter=Control.MOUSE_FILTER_IGNORE
	get_node("HUD").add_child(drive_control_root)
	drive_control_root.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	for item in inputs:
		var id: String=item[0]
		var control:=Button.new()
		control.text=l(item[1])
		control.focus_mode=Control.FOCUS_NONE
		control.add_theme_font_size_override("font_size",18)
		control.button_down.connect(func():
			if not OS.has_feature("mobile") and drive_controls_permitted():
				held[id]=true
		)
		control.button_up.connect(func(): held.erase(id))
		drive_control_root.add_child(control)
		drive_buttons[id]=control
	layout_drive_controls()

func layout_drive_controls() -> void:
	if not is_instance_valid(drive_control_root):
		return
	var width: float=get_viewport().get_visible_rect().size.x
	var rects:=TouchLayout.rectangles(width,drive_buttons.keys(),settings.touch_layout,settings.button_size,settings.touch_margin)
	drive_control_root.offset_left=0
	drive_control_root.offset_right=0
	drive_control_root.offset_bottom=-settings.touch_margin
	drive_control_root.offset_top=-settings.touch_margin-80*settings.button_size
	reset_drive_contacts()
	for id in rects:
		var rect: Rect2=rects[id]
		var control: Button=drive_buttons[id]
		control.add_theme_font_size_override("font_size",clampi(roundi(rect.size.x/6),10,20))
		control.position=rect.position
		control.size=rect.size
		control.custom_minimum_size=Vector2.ZERO

func show_gamepad_settings() -> void:
	if native_abba.active:
		return
	if gamepad_dialog_open:
		return
	gamepad_dialog_open=true
	reset_drive_contacts()
	drive_input.require_release()
	var dialog:=AcceptDialog.new()
	dialog.title=l("Gamepad settings")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(540,320)
	dialog.add_child(contents)
	var help:=Label.new()
	help.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	help.text=l("Left stick: steer. Right/left triggers: forward/reverse. A: brake. Right shoulder: fire. Release controls after changing devices or resuming.")
	contents.add_child(help)
	var enabled:=CheckButton.new()
	enabled.text=l("Enable gamepad")
	enabled.button_pressed=settings.gamepad_enabled
	contents.add_child(enabled)
	enabled.toggled.connect(func(value: bool): settings.gamepad_enabled=value)
	var inverse:=CheckButton.new()
	inverse.text=l("Invert gamepad steering")
	inverse.button_pressed=settings.gamepad_invert_steer
	contents.add_child(inverse)
	inverse.toggled.connect(func(value: bool): settings.gamepad_invert_steer=value)
	for item in [["gamepad_dead_zone","Stick dead zone"],["gamepad_trigger_dead_zone","Trigger dead zone"]]:
		var field: String=item[0]
		var name_key: String=item[1]
		var label:=Label.new()
		label.text=l(name_key)+": %d%%"%roundi(float(settings.get(field))*100)
		contents.add_child(label)
		var slider:=HSlider.new()
		slider.min_value=0.05
		slider.max_value=0.40
		slider.step=0.01
		slider.value=float(settings.get(field))
		slider.custom_minimum_size.y=36
		contents.add_child(slider)
		slider.value_changed.connect(func(value: float):
			settings.set(field,value)
			label.text=l(name_key)+": %d%%"%roundi(value*100)
		)
	var save:=func():
		gamepad_dialog_open=false
		reset_drive_contacts()
		drive_input.require_release()
		if not settings.save_settings() and is_instance_valid(status):
			status.text=l("Settings save failed.")
		dialog.queue_free()
	add_child(dialog)
	dialog.confirmed.connect(save)
	dialog.canceled.connect(save)
	dialog.popup_centered(Vector2i(610,420))

func show_touch_settings() -> void:
	if native_abba.active:
		return
	var dialog:=AcceptDialog.new()
	dialog.title=l("Touch controls")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(560,300)
	dialog.add_child(contents)
	var layout_label:=Label.new()
	layout_label.text=l("Control arrangement")
	contents.add_child(layout_label)
	var choice:=OptionButton.new()
	for id in TouchLayout.PRESETS:
		choice.add_item(l(id))
	choice.select(TouchLayout.PRESETS.find(settings.touch_layout))
	contents.add_child(choice)
	choice.item_selected.connect(func(index: int):
		settings.touch_layout=TouchLayout.PRESETS[index]
		layout_drive_controls()
	)
	for item in [["button_size","Button size",0.8,1.2,0.1],["touch_margin","Screen margin",8.0,48.0,4.0],["sensitivity","Sensitivity",0.5,2.0,0.1]]:
		var field: String=item[0]
		var label:=Label.new()
		label.text=l(item[1])+": "+str(settings.get(field))
		contents.add_child(label)
		var slider:=HSlider.new()
		slider.min_value=item[2]
		slider.max_value=item[3]
		slider.step=item[4]
		slider.value=settings.get(field)
		slider.custom_minimum_size.y=36
		contents.add_child(slider)
		slider.value_changed.connect(func(value: float):
			settings.set(field,value)
			label.text=l(item[1])+": "+str(snappedf(value,0.1))
			layout_drive_controls()
		)
	var save:=func():
		if not settings.save_settings():
			status.text=l("Settings save failed.")
		dialog.queue_free()
	add_child(dialog)
	dialog.confirmed.connect(save)
	dialog.canceled.connect(save)
	dialog.popup_centered(Vector2i(610,420))

func load_template(id: String) -> bool:
	if driving or shared_editing or tutorial.active():
		return false
	var candidate=Templates.create(id)
	if candidate==null:
		status.text=l("Invalid template.")
		return false
	if not Templates.permitted(id,career_results.total_stars(),settings.career):
		status.text=l("Template locked.")
		return false
	var before: Dictionary=model.encode()
	if not model.decode(candidate.encode()):
		return false
	history.record(before,model.encode())
	selected_mode=Templates.SPECS[id]["mode"]
	selected_track=Templates.SPECS[id]["track"]
	group_active=false
	redraw()
	return true

func show_vehicle_library() -> void:
	if driving or shared_editing or tutorial.active():
		return
	var dialog:=AcceptDialog.new()
	dialog.title=l("Vehicle library")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(760,470)
	dialog.add_child(contents)
	var search:=LineEdit.new()
	search.placeholder_text=l("Search vehicles")
	search.max_length=80
	contents.add_child(search)
	var categories:=OptionButton.new()
	for category in Templates.CATEGORIES:
		categories.add_item(l("library_"+category))
	contents.add_child(categories)
	var scroll:=ScrollContainer.new()
	scroll.size_flags_vertical=Control.SIZE_EXPAND_FILL
	scroll.custom_minimum_size.y=350
	contents.add_child(scroll)
	var list:=VBoxContainer.new()
	list.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	scroll.add_child(list)
	var refresh:=func():
		for child in list.get_children():
			list.remove_child(child)
			child.queue_free()
		var query:=search.text.strip_edges().to_lower()
		var category: String=Templates.CATEGORIES[categories.selected]
		for id in Templates.SPECS:
			var spec: Dictionary=Templates.SPECS[id]
			if category!="all" and category!=spec["category"]:
				continue
			if not query.is_empty() and not (id+" "+l(spec["name"])+" "+l(spec["description"])+" "+spec["name"]).to_lower().contains(query):
				continue
			var candidate=Templates.create(id)
			if candidate==null:
				continue
			var info: Dictionary=Templates.describe(candidate)
			var line:=Button.new()
			line.custom_minimum_size.y=92
			line.alignment=HORIZONTAL_ALIGNMENT_LEFT
			line.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
			line.text=l(spec["name"])+" — "+l(spec["description"])+"\n"+l("%d parts · %.0f kg · %d wheels · %d groups")%[info["parts"],info["mass"],info["wheels"],info["groups"]]
			line.disabled=not Templates.permitted(id,career_results.total_stars(),settings.career)
			if line.disabled:
				line.text+=" · "+l("Template locked.")+" ★%d"%maxi(info["stars"],Career.track_requirement(spec["track"]) if spec["mode"] in ["race","track"] else 0)
			var template_id: String=id
			line.pressed.connect(func():
				if load_template(template_id):
					dialog.hide()
					dialog.queue_free()
			)
			list.add_child(line)
		if list.get_child_count()==0:
			var empty:=Label.new()
			empty.text=l("No matching vehicles.")
			list.add_child(empty)
	search.text_changed.connect(func(_value: String): refresh.call())
	categories.item_selected.connect(func(_index: int): refresh.call())
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	refresh.call()
	dialog.popup_centered(Vector2i(800,550))

func user_library_allowed() -> bool:
	return not driving and not shared_editing and not tutorial.active()

func load_user_blueprint(id: int) -> bool:
	if not user_library_allowed():
		return false
	var design: Dictionary=user_library.design_for(id)
	if design.is_empty():
		return false
	var before: Dictionary=model.encode()
	if not model.decode(design):
		return false
	history.record(before,model.encode())
	group_active=false
	redraw()
	status.text=l("Blueprint loaded.")
	return true

func confirm_library_action(parent: Window, question: String, action: Callable) -> void:
	var confirm:=ConfirmationDialog.new()
	confirm.title=l("My blueprints")
	confirm.dialog_text=question
	parent.add_child(confirm)
	confirm.confirmed.connect(func():
		if user_library_allowed():
			action.call()
		confirm.queue_free()
	)
	confirm.canceled.connect(confirm.queue_free)
	confirm.popup_centered(Vector2i(540,180))

func show_user_library() -> void:
	if not user_library_allowed() or is_instance_valid(user_library_dialog):
		return
	var loaded: bool=user_library.read_library()
	var dialog:=AcceptDialog.new()
	user_library_dialog=dialog
	dialog.title=l("My blueprints")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(790,480)
	dialog.add_child(contents)
	var search:=LineEdit.new()
	search.placeholder_text=l("Search blueprints")
	search.max_length=48
	contents.add_child(search)
	var list:=ItemList.new()
	list.custom_minimum_size.y=200
	list.size_flags_vertical=Control.SIZE_EXPAND_FILL
	contents.add_child(list)
	var name:=LineEdit.new()
	name.placeholder_text=l("Blueprint name")
	name.max_length=48
	contents.add_child(name)
	var info:=Label.new()
	info.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(info)
	var message:=Label.new()
	message.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(message)
	var selected_id:=func() -> int:
		var indexes:=list.get_selected_items()
		return int(list.get_item_metadata(indexes[0])) if not indexes.is_empty() else 0
	var refresh:=func():
		var previous: int=selected_id.call()
		list.clear()
		for id in user_library.search(search.text):
			var entry: Dictionary=user_library.entries[id]
			list.add_item("%s · %d %s"%[entry["name"],entry["design"]["parts"].size(),l("parts")])
			var index:=list.item_count-1
			list.set_item_metadata(index,id)
			if id==previous:
				list.select(index)
		info.text=l("Saved blueprints %d/%d")%[user_library.entries.size(),UserLibrary.LIMIT]
	var report:=func(ok: bool):
		message.text=l("Library updated.") if ok else l("Library change failed. Check name, capacity or file.")
		if ok:
			refresh.call()
	list.item_selected.connect(func(index: int):
		var id: int=list.get_item_metadata(index)
		name.text=user_library.entries[id]["name"]
		var candidate=Blueprint.new()
		if candidate.decode(user_library.design_for(id)):
			var error: String=candidate.drive_error()
			var mass:=0.0
			for part in candidate.parts.values():
				mass+=float(Catalog.TYPES[part["kind"]]["mass"])
			info.text=l("Saved blueprints %d/%d")%[user_library.entries.size(),UserLibrary.LIMIT]+" | %.0f kg"%mass+" | "+l("Ready" if error.is_empty() else error)
	)
	search.text_changed.connect(func(_value: String): refresh.call())
	var operations:=HBoxContainer.new()
	contents.add_child(operations)
	var add:=button(operations,"Save as new",func():
		if user_library_allowed():
			report.call(user_library.create(name.text,model.encode())>0)
	)
	var load_button:=button(operations,"Load",func():
		if load_user_blueprint(selected_id.call()):
			dialog.hide()
			dialog.queue_free()
	)
	var update_button:=button(operations,"Overwrite selected",func():
		var id: int=selected_id.call()
		if user_library.entries.has(id):
			var snapshot: Dictionary=model.encode()
			confirm_library_action(dialog,l("Overwrite blueprint %s?")%user_library.entries[id]["name"],func(): report.call(user_library.update(id,snapshot)))
	)
	var rename_button:=button(operations,"Rename",func():
		if user_library_allowed():
			report.call(user_library.rename_entry(selected_id.call(),name.text))
	)
	var manage:=HBoxContainer.new()
	contents.add_child(manage)
	var copy_button:=button(manage,"Duplicate",func():
		if user_library_allowed():
			report.call(user_library.duplicate_entry(selected_id.call(),name.text)>0)
	)
	var delete_button:=button(manage,"Delete",func():
		var id: int=selected_id.call()
		if user_library.entries.has(id):
			confirm_library_action(dialog,l("Delete blueprint %s permanently?")%user_library.entries[id]["name"],func(): report.call(user_library.remove_entry(id)))
	)
	var slot_button:=button(manage,"Copy current slot",func():
		if not user_library_allowed():
			return
		var candidate=Blueprint.new()
		report.call(Store.load_blueprint(candidate,slot) and user_library.create(name.text,candidate.encode())>0)
	)
	var exchange:=HBoxContainer.new()
	contents.add_child(exchange)
	button(exchange,"Copy JSON",func():
		var payload: String=user_library.export_text(selected_id.call())
		if not payload.is_empty():
			show_blueprint_json(dialog,payload,"",Callable())
	)
	var import_button:=button(exchange,"Import JSON",func():
		if user_library_allowed():
			show_blueprint_json(dialog,"",name.text,report)
	)
	if not loaded:
		message.text=l("Library file is invalid. No changes will be written.")
		for control in [add,update_button,rename_button,copy_button,delete_button,slot_button,import_button]:
			control.disabled=true
		load_button.disabled=user_library.entries.is_empty()
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	refresh.call()
	dialog.popup_centered(Vector2i(830,600))

func show_blueprint_json(parent: Window,payload: String,initial_name: String,report: Callable) -> void:
	var dialog:=AcceptDialog.new()
	var exporting:=not payload.is_empty()
	dialog.title=l("Copy JSON" if exporting else "Import JSON")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(680,380)
	dialog.add_child(contents)
	var name:=LineEdit.new()
	name.placeholder_text=l("Blueprint name")
	name.max_length=48
	name.text=initial_name
	name.visible=not exporting
	contents.add_child(name)
	var editor:=TextEdit.new()
	editor.text=payload
	editor.editable=not exporting
	editor.custom_minimum_size.y=260
	editor.size_flags_vertical=Control.SIZE_EXPAND_FILL
	contents.add_child(editor)
	var controls:=HBoxContainer.new()
	contents.add_child(controls)
	var hint:=Label.new()
	contents.add_child(hint)
	if exporting:
		button(controls,"Copy to clipboard",func():
			DisplayServer.clipboard_set(payload)
			hint.text=l("JSON copied.")
		)
	else:
		button(controls,"Paste from clipboard",func():
			var value:=DisplayServer.clipboard_get()
			if value.length()<=Store.MAX_BYTES and value.to_utf8_buffer().size()<=Store.MAX_BYTES:
				editor.text=value
			else:
				hint.text=l("JSON too large.")
		)
		button(controls,"Import",func():
			if not user_library_allowed():
				return
			var id: int=user_library.import_text(name.text,editor.text)
			if report.is_valid():
				report.call(id>0)
			if id>0:
				dialog.hide()
				dialog.queue_free()
			else:
				hint.text=l("Library change failed. Check name, capacity or file.")
		)
	parent.add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(720,460))

func show_recovery() -> void:
	if not user_library_allowed() or not recovery.pending:
		return
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Recover draft")
	dialog.dialog_text=l("A previous editor draft exists. Restore it, discard it, or cancel to keep it protected.")
	dialog.get_ok_button().text=l("Restore draft")
	dialog.add_button(l("Discard draft"),true,"discard")
	add_child(dialog)
	dialog.confirmed.connect(func():
		var before: Dictionary=model.encode()
		if recovery.restore(model):
			history.record(before,model.encode())
			redraw()
			status.text=l("Draft restored.")
		else:
			status.text=l("Recovery file is invalid. It was preserved.")
		dialog.queue_free()
	)
	dialog.custom_action.connect(func(action: StringName):
		if action=="discard":
			if recovery.discard():
				status.text=l("Draft discarded.")
			else:
				status.text=l("Save failed.")
			dialog.hide()
			dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(640,240))

func diagnostic_context() -> Dictionary:
	return {"version":ProjectSettings.get_setting("application/config/version","unknown"),
		"platform":OS.get_name(),"renderer":RenderingServer.get_current_rendering_method(),
		"driver":RenderingServer.get_current_rendering_driver_name(),
		"gpu":RenderingServer.get_video_adapter_name(),
		"gpu_api":RenderingServer.get_video_adapter_api_version(),
		"physics_backend":ProjectSettings.get_setting("physics/3d/physics_engine","DEFAULT"),
		"display_hz":DisplayServer.screen_get_refresh_rate() if DisplayServer.get_name()!="headless" else -1.0,
		"shadows":settings.shadows,"actual_scale":get_viewport().scaling_3d_scale,"msaa":get_viewport().msaa_3d,
		"vsync":DisplayServer.window_get_vsync_mode() if DisplayServer.get_name()!="headless" else -1,
		"viewport":str(get_viewport().get_visible_rect().size),
		"window_pixels":str(DisplayServer.window_get_size()) if DisplayServer.get_name()!="headless" else "headless",
		"mode":"network:"+network.drive.mode if network_driving and is_instance_valid(network.drive) else (selected_mode if driving else "editor"),
		"parts":model.parts.size(),"profile":settings.graphics_profile,"target_fps":settings.fps,
		"native_pose_extension":native_pose_bridge.available(),"backend":native_backend(),"stock_3d":not get_viewport().disable_3d,"native_material_contract":"CVM5 Burley/GGX",
		"physics_hz":Engine.physics_ticks_per_second,"requested_physics_hz":settings.physics_hz,
		"network":network.state+" peers="+str(network.players.size())}

func diagnostic_key() -> String:
	var info: Dictionary=diagnostic_context()
	# Auto tier changes are deliberately part of the same sample.
	info.erase("actual_scale")
	info.erase("msaa")
	return str(info)+"|"+str(settings.shadows)

func update_device_report(delta: float) -> void:
	if not device_report.active:
		return
	if report_context_key!=diagnostic_key():
		device_report.cancel()
		status.text=l("Measurement cancelled: settings or session changed.")
		return
	var metrics: Dictionary=quality.report()
	metrics["memory_bytes"]=Performance.get_monitor(Performance.MEMORY_STATIC)
	if native_render_gate.active() and is_instance_valid(native_stream_owner):
		metrics["native_stats"]=native_stream_owner.call("stream_stats")
	device_report.observe(delta,metrics)
	if device_report.complete:
		status.text=l("Device report ready. Open Device report to copy.")
		trace.event("device_report",{"report":device_report.text()})
	elif not device_report.active:
		status.text=l("Measurement interrupted.")

func copy_full_log() -> void:
	trace.event("copy_log",diagnostic_context())
	var contents:=PerformanceTrace.read_full_log()
	if contents.is_empty():
		status.text=l("Log unavailable.")
		return
	DisplayServer.clipboard_set(contents)
	status.text=l("Full log copied.")

func show_device_report() -> void:
	if native_abba.active:
		return
	var dialog:=AcceptDialog.new()
	dialog.title=l("Device report")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(760,400)
	dialog.add_child(contents)
	var note:=Label.new()
	note.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	note.text=l("Measure for 20 seconds while playing. No identifiers, IP addresses or blueprint contents are included.")
	contents.add_child(note)
	var output:=TextEdit.new()
	output.editable=false
	output.custom_minimum_size.y=260
	output.size_flags_vertical=Control.SIZE_EXPAND_FILL
	output.text=device_report.text() if device_report.complete else (l("Measurement running.") if device_report.active else l("No completed measurement."))
	contents.add_child(output)
	var controls:=HBoxContainer.new()
	contents.add_child(controls)
	button(controls,"Start measurement",func():
		if native_backend()=="native_starting" or native_preview_pending:
			note.text="Wait until the renderer is active before measuring."
			return
		var counters:=PackedInt64Array()
		if native_render_gate.active() and is_instance_valid(native_stream_owner):
			counters=native_stream_owner.call("stream_stats")
		report_context_key=diagnostic_key()
		device_report.start(diagnostic_context(),counters)
		dialog.hide()
		dialog.queue_free()
		status.text=l("Measurement started. Play for 20 seconds.")
	)
	button(controls,"Copy to clipboard",func():
		if device_report.complete:
			DisplayServer.clipboard_set(device_report.text())
			note.text=l("Report copied.")
	)
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(800,480))

func show_paint_dialog() -> void:
	if driving or not model.has_cell(cursor):
		status.text=l("Select a part to paint.")
		return
	var anchor: Vector3i=model.anchor_at(cursor)
	var selected: Dictionary=model.parts[anchor]
	var id: int=selected["id"]
	var edit_model=model
	var revision: int=network.build_revision
	var token: int=network.build_token
	var shared:=shared_editing
	var mirror:=symmetry
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Paint")+" — "+l(Catalog.TYPES[selected["kind"]]["name"])
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(470,280)
	dialog.add_child(contents)
	var choice:=OptionButton.new()
	for i in range(Paint.NAMES.size()):
		choice.add_item(l(Paint.NAMES[i]),i)
	choice.select(int(selected.get("paint",0)))
	choice.custom_minimum_size.y=55
	contents.add_child(choice)
	var swatch:=ColorRect.new()
	swatch.custom_minimum_size.y=95
	swatch.color=Paint.body_color(Catalog.TYPES[selected["kind"]]["color"],choice.selected)
	contents.add_child(swatch)
	choice.item_selected.connect(func(index: int):
		swatch.color=Paint.body_color(Catalog.TYPES[selected["kind"]]["color"],index)
	)
	var hint:=Label.new()
	hint.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	hint.text=l("Paint changes appearance only. Mirror mode paints both matching anchors.")
	contents.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(func():
		if not driving and shared_editing==shared and model==edit_model and model.parts.has(anchor) and model.parts[anchor]["id"]==id:
			if shared:
				if network.build_token==token:
					network.submit_build({"type":"paint","cell":[anchor.x,anchor.y,anchor.z],"part":id,"paint":choice.selected,"mirror":mirror},revision)
			else:
				var before: Dictionary=model.encode()
				if Commands.paint(model,anchor,choice.selected,mirror):
					history.record(before,model.encode())
					redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(530,360))

func catalog_career() -> bool:
	return settings.career and not tutorial.active() and not shared_editing

func select_catalog_part(id: String) -> bool:
	if driving or not Career.available(id,career_results.total_stars(),catalog_career()):
		return false
	kind=id
	catalog_page=Catalog.TYPES.keys().find(id)/PAGE_SIZE
	fill_catalog()
	select_editor_tab("parts")
	update_status()
	return true

func show_part_catalog() -> void:
	if driving or is_instance_valid(part_browser):
		return
	var dialog:=AcceptDialog.new()
	part_browser=dialog
	dialog.title=l("Part catalog")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(840,490)
	dialog.add_child(contents)
	var filters:=HBoxContainer.new()
	contents.add_child(filters)
	var search:=LineEdit.new()
	search.placeholder_text=l("Search parts")
	search.max_length=80
	search.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	filters.add_child(search)
	var categories:=OptionButton.new()
	for cat in Browser.CATEGORIES:
		categories.add_item(l("catalog_"+cat))
	filters.add_child(categories)
	var unlocked:=CheckButton.new()
	unlocked.text=l("Available only")
	filters.add_child(unlocked)
	var split:=HBoxContainer.new()
	split.size_flags_vertical=Control.SIZE_EXPAND_FILL
	contents.add_child(split)
	var list:=ItemList.new()
	list.custom_minimum_size=Vector2(340,350)
	list.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	split.add_child(list)
	var right:=VBoxContainer.new()
	right.custom_minimum_size.x=420
	right.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	split.add_child(right)
	var viewport_box:=SubViewportContainer.new()
	viewport_box.stretch=true
	viewport_box.custom_minimum_size=Vector2(280,135)
	viewport_box.mouse_filter=Control.MOUSE_FILTER_IGNORE
	right.add_child(viewport_box)
	var viewport:=SubViewport.new()
	viewport.own_world_3d=true
	viewport.render_target_update_mode=SubViewport.UPDATE_ONCE
	viewport_box.add_child(viewport)
	var display:=Node3D.new()
	viewport.add_child(display)
	var preview_light:=DirectionalLight3D.new()
	preview_light.rotation_degrees=Vector3(-45,-35,0)
	viewport.add_child(preview_light)
	var fill_light:=DirectionalLight3D.new()
	fill_light.rotation_degrees=Vector3(-25,150,0)
	fill_light.light_energy=0.45
	viewport.add_child(fill_light)
	var view_camera:=Camera3D.new()
	viewport.add_child(view_camera)
	view_camera.current=true
	var scroll:=ScrollContainer.new()
	scroll.custom_minimum_size.y=175
	scroll.size_flags_vertical=Control.SIZE_EXPAND_FILL
	right.add_child(scroll)
	var details:=Label.new()
	details.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	details.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	scroll.add_child(details)
	var actions:=HBoxContainer.new()
	right.add_child(actions)
	var chosen: Array[String]=[kind]
	var select_button:=button(actions,"Choose part",func():
		if select_catalog_part(chosen[0]):
			dialog.hide()
			dialog.queue_free()
	)
	var favorite:=button(actions,"Favorite",func(): pass)
	var note:=Label.new()
	contents.add_child(note)
	var inspect:=func(id: String):
		chosen[0]=id
		for child in display.get_children():
			display.remove_child(child)
			child.queue_free()
		select_button.disabled=not Career.available(id,career_results.total_stars(),catalog_career())
		favorite.disabled=not Catalog.TYPES.has(id)
		favorite.text=l("Remove favorite" if settings.favorite_parts.has(id) else "Add favorite")
		if not Catalog.TYPES.has(id):
			details.text=l("No matching parts.")
			viewport.render_target_update_mode=SubViewport.UPDATE_ONCE
			return
		var mesh:=Visuals.part(id)
		mesh.position=-Catalog.local_center(id)
		display.add_child(mesh)
		var extent: float=maxf(1,Vector3(Catalog.size_of(id)).length())
		view_camera.position=Vector3(1.0,0.75,1.3).normalized()*extent*2.0
		view_camera.look_at(Vector3.ZERO)
		viewport.render_target_update_mode=SubViewport.UPDATE_ONCE
		details.text=Browser.details(id,settings.locale)
		if select_button.disabled:
			details.text+="\n"+l("Locked part: %s")%l(Catalog.TYPES[id]["name"])
	var refresh:=func():
		var previous: String=chosen[0]
		list.clear()
		var ids:=Browser.find_parts(search.text,Browser.CATEGORIES[categories.selected],settings.favorite_parts,career_results.total_stars(),catalog_career(),unlocked.button_pressed)
		var index:=0
		for id in ids:
			var title: String=l(Catalog.TYPES[id]["name"])
			if settings.favorite_parts.has(id):
				title="★ "+title
			if not Career.available(id,career_results.total_stars(),catalog_career()):
				title+=" · ★%d"%Career.required(id)
			list.add_item(title)
			list.set_item_metadata(list.item_count-1,id)
			if id==previous:
				index=list.item_count-1
		note.text=l("Matching parts: %d / %d")%[ids.size(),Catalog.TYPES.size()]
		if ids.is_empty():
			inspect.call("")
		else:
			list.select(index)
			inspect.call(ids[index])
	list.item_selected.connect(func(index: int): inspect.call(String(list.get_item_metadata(index))))
	list.item_activated.connect(func(index: int):
		if select_catalog_part(String(list.get_item_metadata(index))):
			dialog.hide()
			dialog.queue_free()
	)
	favorite.pressed.connect(func():
		var id: String=chosen[0]
		if not Catalog.TYPES.has(id):
			return
		var old: Array[String]=settings.favorite_parts.duplicate()
		if settings.favorite_parts.has(id):
			settings.favorite_parts.erase(id)
		else:
			settings.favorite_parts.append(id)
		if not settings.save_settings():
			settings.favorite_parts=old
			note.text=l("Settings save failed.")
		else:
			refresh.call()
	)
	search.text_changed.connect(func(_value: String): refresh.call())
	categories.item_selected.connect(func(_index: int): refresh.call())
	unlocked.toggled.connect(func(_value: bool): refresh.call())
	add_child(dialog)
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(890,575))
	refresh.call()

func weapon_status(weapons: Node3D) -> String:
	if not is_instance_valid(weapons):
		return ""
	var info: Dictionary=weapons.group_status(assembly,weapon_group)
	return " | "+l("Weapon group %s | %d/%d | Heat %d%%")%[l("All weapons") if weapon_group==0 else str(weapon_group),info["ammo"],info["reserve"],roundi(float(info["heat"])*100)]+(" | "+l("Cooling") if info["overheated"] else "")+(" | "+l("No weapon power") if info["power_blocked"] else "")

func show_weapon_setup() -> void:
	if driving or not model.has_cell(cursor):
		status.text=l("Select a weapon module.")
		return
	var anchor: Vector3i=model.anchor_at(cursor)
	var part: Dictionary=model.parts[anchor]
	if not Catalog.TYPES[part["kind"]].get("weapon",false):
		status.text=l("Select a weapon module.")
		return
	var original: Dictionary=part.get("weapon_config",Blueprint.WeaponConfig.DEFAULT)
	var edit_model=model
	var id: int=part["id"]
	var shared:=shared_editing
	var token: int=network.build_token
	var revision: int=network.build_revision
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Weapon setup")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(490,240)
	dialog.add_child(contents)
	var groups:=OptionButton.new()
	for i in range(1,5):
		groups.add_item(l("Weapon group")+" "+str(i),i)
	groups.select(original["group"]-1)
	contents.add_child(groups)
	var powered:=CheckButton.new()
	powered.text=l("Require battery power")
	powered.button_pressed=original["powered"]
	contents.add_child(powered)
	var note:=Label.new()
	note.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	note.text=l("Powered modules need a connected charged battery. All modules heat up when firing and cool automatically.")
	contents.add_child(note)
	add_child(dialog)
	dialog.confirmed.connect(func():
		if not driving and shared_editing==shared and model==edit_model and model.parts.has(anchor) and model.parts[anchor]["id"]==id:
			var config: Dictionary={"group":groups.get_selected_id(),"powered":powered.button_pressed}
			if shared:
				if network.build_token==token:
					network.submit_build({"type":"weapon_config","cell":[anchor.x,anchor.y,anchor.z],"part":id,"config":config},revision)
			else:
				var before: Dictionary=model.encode()
				if model.configure_weapon(anchor,config):
					history.record(before,model.encode())
					redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(550,320))

func show_wheel_setup() -> void:
	if driving or not model.has_cell(cursor):
		status.text=l("Select a wheel to tune.")
		return
	var anchor: Vector3i=model.anchor_at(cursor)
	var part: Dictionary=model.parts[anchor]
	if not Catalog.is_wheel(part["kind"]):
		status.text=l("Select a wheel to tune.")
		return
	var original:=Blueprint.WheelConfig.normalize(part.get("wheel_config",{}))
	var edit_model=model
	var id: int=part["id"]
	var shared:=shared_editing
	var token: int=network.build_token
	var revision: int=network.build_revision
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Wheel setup")+" — "+l(Catalog.TYPES[part["kind"]]["name"])
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(620,420)
	dialog.add_child(contents)
	var scroll:=ScrollContainer.new()
	scroll.custom_minimum_size.y=310
	scroll.size_flags_vertical=Control.SIZE_EXPAND_FILL
	contents.add_child(scroll)
	var fields:=VBoxContainer.new()
	fields.size_flags_horizontal=Control.SIZE_EXPAND_FILL
	scroll.add_child(fields)
	var labels: Dictionary={"spring":"Spring stiffness (%)","travel":"Suspension travel (%)","damping":"Damping (%)","grip":"Grip (%)","steering":"Steering response (%)","drive":"Drive share (%)","brake":"Brake response (%)"}
	var controls: Dictionary={}
	var spec: Dictionary=Catalog.TYPES[part["kind"]]
	for key in Blueprint.WheelConfig.FIELDS:
		var line:=HBoxContainer.new()
		fields.add_child(line)
		var label:=Label.new()
		label.text=l(labels[key])
		label.size_flags_horizontal=Control.SIZE_EXPAND_FILL
		line.add_child(label)
		var spin:=SpinBox.new()
		var limits: Array=Blueprint.WheelConfig.FIELDS[key]
		spin.min_value=limits[0]
		spin.max_value=limits[1]
		spin.step=5
		spin.value=original[key]
		spin.custom_minimum_size=Vector2(160,40)
		spin.editable=not ((key=="drive" and not spec.get("drive",false)) or (key=="steering" and not spec.get("steer",false)))
		line.add_child(spin)
		controls[key]=spin
	var mirror:=CheckButton.new()
	mirror.text=l("Tune mirrored wheel")
	mirror.button_pressed=symmetry
	contents.add_child(mirror)
	var defaults:=Button.new()
	defaults.text=l("Reset wheel settings")
	contents.add_child(defaults)
	defaults.pressed.connect(func():
		for key in controls:
			controls[key].value=100
	)
	var hint:=Label.new()
	hint.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	hint.text=l("100% is the factory setting. Negative steering reverses steering direction. Drive and steering apply only to wheels with those roles.")
	contents.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(func():
		if not driving and shared_editing==shared and model==edit_model and model.parts.has(anchor) and model.parts[anchor]["id"]==id:
			var config: Dictionary={}
			for key in controls:
				config[key]=int(controls[key].value)
			if shared:
				if network.build_token==token:
					network.submit_build({"type":"wheel_config","cell":[anchor.x,anchor.y,anchor.z],"part":id,"config":config,"mirror":mirror.button_pressed},revision)
			else:
				var before: Dictionary=model.encode()
				if Commands.tune_wheel(model,anchor,config,mirror.button_pressed):
					history.record(before,model.encode())
					redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(680,550))

func gear_label(mode: String,gear: int) -> String:
	if mode=="direct":
		return l("Direct drive")
	var selected: String="R" if gear==-1 else ("N" if gear==0 else str(gear))
	return l("Gear %s")%selected+" ("+l("Automatic gearbox" if mode=="auto" else "Manual gearbox")+")"

func show_transmission_setup() -> void:
	if driving or not model.has_cell(cursor):
		status.text=l("Select the cab to configure transmission.")
		return
	var anchor: Vector3i=model.anchor_at(cursor)
	var part: Dictionary=model.parts[anchor]
	if part["kind"]!="cab":
		status.text=l("Select the cab to configure transmission.")
		return
	var edit_model=model
	var id: int=part["id"]
	var shared:=shared_editing
	var token: int=network.build_token
	var revision: int=network.build_revision
	var config:=Blueprint.TransmissionConfig.normalize(part.get("transmission",{}))
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Transmission")
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(590,280)
	dialog.add_child(contents)
	var mode:=OptionButton.new()
	for title in ["Direct drive","Automatic gearbox","Manual gearbox"]:
		mode.add_item(l(title))
	mode.select(Blueprint.TransmissionConfig.MODES.find(config["mode"]))
	contents.add_child(mode)
	var profile:=OptionButton.new()
	for title in ["Road gearing","Crawl gearing","Sport gearing"]:
		profile.add_item(l(title))
	profile.select(Blueprint.TransmissionConfig.PROFILES.find(config["profile"]))
	profile.disabled=mode.selected==0
	contents.add_child(profile)
	mode.item_selected.connect(func(index: int): profile.disabled=index==0)
	var hint:=Label.new()
	hint.text=l("Four forward gears. Manual mode includes neutral. Use reverse input for reverse gear. Gear changes briefly interrupt traction.")
	hint.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	contents.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(func():
		if not driving and shared_editing==shared and model==edit_model and model.parts.has(anchor) and model.parts[anchor]["id"]==id:
			var updated: Dictionary={"mode":Blueprint.TransmissionConfig.MODES[mode.selected],"profile":Blueprint.TransmissionConfig.PROFILES[profile.selected]}
			if shared:
				if network.build_token==token:
					network.submit_build({"type":"transmission","cell":[anchor.x,anchor.y,anchor.z],"part":id,"config":updated},revision)
			else:
				var before: Dictionary=model.encode()
				if model.configure_transmission(anchor,updated) and before!=model.encode():
					history.record(before,model.encode())
					redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(640,350))

func show_actuator_setup() -> void:
	if driving or not model.has_cell(cursor):
		status.text=l("Select a powered actuator.")
		return
	var anchor: Vector3i=model.anchor_at(cursor)
	var part: Dictionary=model.parts[anchor]
	var config:=Blueprint.ActuatorConfig.normalize(part["kind"],part.get("actuator_config",{}))
	if config.is_empty():
		status.text=l("Select a powered actuator.")
		return
	var edit_model=model
	var id: int=part["id"]
	var shared:=shared_editing
	var token: int=network.build_token
	var revision: int=network.build_revision
	var dialog:=ConfirmationDialog.new()
	dialog.title=l("Actuator setup")+" — "+l(Catalog.TYPES[part["kind"]]["name"])
	var contents:=VBoxContainer.new()
	contents.custom_minimum_size=Vector2(610,350)
	dialog.add_child(contents)
	var controls: Dictionary={}
	var labels: Dictionary={"range":"Travel limit (%)","speed":"Actuator speed (%)","force":"Actuator force (%)","initial":"Initial target (%)"}
	for key in Blueprint.ActuatorConfig.FIELDS:
		var line:=HBoxContainer.new()
		contents.add_child(line)
		var label:=Label.new()
		label.text=l(labels[key])
		label.size_flags_horizontal=Control.SIZE_EXPAND_FILL
		line.add_child(label)
		var spin:=SpinBox.new()
		var limits: Array=Blueprint.ActuatorConfig.FIELDS[key]
		spin.min_value=limits[0]
		spin.max_value=limits[1]
		spin.step=5
		spin.value=config[key]
		spin.custom_minimum_size=Vector2(155,40)
		line.add_child(spin)
		controls[key]=spin
	var bipolar:=CheckButton.new()
	bipolar.text=l("Bidirectional analog servo")
	bipolar.button_pressed=config["bipolar"]
	bipolar.disabled=Catalog.TYPES[part["kind"]]["actuator"]!="servo"
	contents.add_child(bipolar)
	var reset:=Button.new()
	reset.text=l("Reset actuator settings")
	contents.add_child(reset)
	reset.pressed.connect(func():
		for key in controls:
			controls[key].value=Blueprint.ActuatorConfig.FIELDS[key][2]
		bipolar.button_pressed=false
	)
	var hint:=Label.new()
	hint.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	hint.text=l("Initial target is a requested position, not a spawn offset. Bidirectional servo maps signal 0–1 to negative–positive angle. More force or speed increases energy demand.")
	contents.add_child(hint)
	add_child(dialog)
	dialog.confirmed.connect(func():
		if not driving and shared_editing==shared and model==edit_model and model.parts.has(anchor) and model.parts[anchor]["id"]==id:
			var updated: Dictionary={"bipolar":bipolar.button_pressed}
			for key in controls:
				updated[key]=int(controls[key].value)
			if shared:
				if network.build_token==token:
					network.submit_build({"type":"actuator_config","cell":[anchor.x,anchor.y,anchor.z],"part":id,"config":updated},revision)
			else:
				var before: Dictionary=model.encode()
				if model.configure_actuator(anchor,updated) and model.encode()!=before:
					history.record(before,model.encode())
					redraw()
		dialog.queue_free()
	)
	dialog.canceled.connect(dialog.queue_free)
	dialog.popup_centered(Vector2i(680,470))
