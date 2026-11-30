extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const Store = preload("res://scripts/persistence/blueprint_store.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
const Ground = preload("res://scripts/simulation/test_ground.gd")

const Challenge = preload("res://scripts/simulation/challenge.gd")

var model = Blueprint.new()
var selected_mode := "sandbox"
var challenge: Node3D
var world: Node3D
var preview: Node3D
var cursor_node: MeshInstance3D
var camera: Camera3D
var vehicle: VehicleBody3D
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
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.58, 0.75, 0.86)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.85, 0.91, 1.0)
	env.environment.ambient_light_energy = 0.75
	add_child(env)
	var light := DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-48, -35, 0)
	light.light_energy = 1.15
	light.shadow_enabled = true
	add_child(light)
	camera = Camera3D.new()
	camera.fov = 65
	add_child(camera)
	camera.current = true
	model.starter()
	show_editor()

func clear_mode() -> void:
	held.clear()
	touches.clear()
	drive_buttons.clear()
	if has_node("HUD/DriveControls"):
		var old_controls := get_node("HUD/DriveControls")
		old_controls.get_parent().remove_child(old_controls)
		old_controls.queue_free()
	vehicle = null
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
	status.add_theme_font_size_override("font_size", 20)
	status.add_theme_color_override("font_shadow_color", Color.BLACK)
	status.add_theme_constant_override("shadow_offset_x", 1)
	status.add_theme_constant_override("shadow_offset_y", 2)
	panel.add_child(status)

func row() -> HBoxContainer:
	var bar := HBoxContainer.new()
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	panel.add_child(bar)
	return bar

func button(bar: HBoxContainer, title: String, callback: Callable) -> Button:
	var control := Button.new()
	control.text = title
	control.custom_minimum_size = Vector2(64, 52)
	control.add_theme_font_size_override("font_size", 18)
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
	preview = Node3D.new()
	world.add_child(preview)
	cursor_node = Visuals.box(Vector3(1.02, 1.02, 1.02), Color(0.9, 0.85, 0.25, 0.32))
	var mat: StandardMaterial3D = cursor_node.material_override
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	cursor_node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	world.add_child(cursor_node)
	var tools := row()
	button(tools, "Test", start_test)
	button(tools, "Save", save_design)
	button(tools, "Load", load_design)
	button(tools, "Starter", func(): model.starter(); redraw())
	button(tools, "Empty", func(): model.clear(); redraw())
	button(tools, "Orbit -", func(): orbit -= 0.35; update_editor_camera())
	button(tools, "Orbit +", func(): orbit += 0.35; update_editor_camera())
	button(tools, "Zoom -", func(): zoom = minf(30, zoom + 2); update_editor_camera())
	button(tools, "Zoom +", func(): zoom = maxf(5, zoom - 2); update_editor_camera())
	var modes := row()
	button(modes, "Battle", func(): selected_mode = "battle"; update_status())
	button(modes, "Delivery", func(): selected_mode = "cargo"; update_status())
	button(modes, "Sandbox", func(): selected_mode = "sandbox"; update_status())
	var catalog := row()
	var index := 0
	for id in Catalog.TYPES:
		if index == 6:
			catalog = modes
		index += 1
		var part_id: String = id
		button(catalog, Catalog.TYPES[id]["name"], func(): kind = part_id; update_status())
	var edits := row()
	button(edits, "Place", place)
	button(edits, "Delete", func(): model.remove(cursor); redraw())
	button(edits, "Rotate", rotate_part)
	button(edits, "X-", func(): move_cursor(Vector3i.LEFT))
	button(edits, "X+", func(): move_cursor(Vector3i.RIGHT))
	button(edits, "Z-", func(): move_cursor(Vector3i.FORWARD))
	button(edits, "Z+", func(): move_cursor(Vector3i.BACK))
	button(edits, "Y-", func(): move_cursor(Vector3i.DOWN))
	button(edits, "Y+", func(): move_cursor(Vector3i.UP))
	redraw()
	update_editor_camera()

func move_cursor(direction: Vector3i) -> void:
	if Blueprint.in_bounds(cursor + direction):
		cursor += direction
		cursor_node.position = Vector3(cursor)
		update_status()
		update_editor_camera()

func place() -> void:
	if model.add(cursor, kind, yaw):
		redraw()
	else:
		status.text = "Cannot place: occupied cell or construction limit."

func rotate_part() -> void:
	if model.rotate(cursor):
		redraw()
	else:
		yaw = (yaw + 1) % 4
		update_status()

func redraw() -> void:
	for child in preview.get_children():
		preview.remove_child(child)
		child.queue_free()
	for cell in model.parts:
		var data: Dictionary = model.parts[cell]
		var visual: Node3D = Visuals.part(data["kind"])
		visual.position = Vector3(cell)
		visual.rotation.y = float(data["yaw"]) * PI / 2.0
		preview.add_child(visual)
	cursor_node.position = Vector3(cursor)
	update_status()

func update_status() -> void:
	status.text = "BUILD | %s | %s | %s | %d° | %d/%d" % [selected_mode.to_upper(), Catalog.TYPES[kind]["name"], str(cursor), yaw * 90, model.parts.size(), Blueprint.LIMIT]

func update_editor_camera() -> void:
	var target := Vector3(cursor) * 0.55
	camera.position = target + Vector3(sin(orbit) * zoom, zoom * 0.70, -cos(orbit) * zoom)
	camera.look_at(target)

func save_design() -> void:
	status.text = "Blueprint saved." if Store.save_blueprint(model) else "Save failed."

func load_design() -> void:
	if Store.load_blueprint(model):
		redraw()
		status.text = "Blueprint loaded."
	else:
		status.text = "No valid blueprint found."

func start_test() -> void:
	var error: String = model.drive_error()
	if not error.is_empty():
		status.text = error
		return
	var required := "pulse" if selected_mode == "battle" else ("cargo" if selected_mode == "cargo" else "")
	if not required.is_empty():
		var found := false
		for part in model.parts.values():
			if part["kind"] == required:
				found = true
		if not found:
			status.text = "Add a %s module first." % required
			return
	driving = true
	clear_mode()
	Ground.create(world)
	spawn_vehicle()
	status.text = "%s | WASD / arrows / gamepad / touch | F to fire" % selected_mode.to_upper()
	var top := row()
	button(top, "Build", show_editor)
	button(top, "Reset", spawn_vehicle)
	telemetry = Label.new()
	telemetry.add_theme_font_size_override("font_size", 22)
	top.add_child(telemetry)
	var layer: CanvasLayer = get_node("HUD")
	var controls := HBoxContainer.new()
	controls.name = "DriveControls"
	layer.add_child(controls)
	controls.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	controls.offset_left = 16
	controls.offset_right = -16
	controls.offset_top = -106
	controls.offset_bottom = -16
	controls.alignment = BoxContainer.ALIGNMENT_CENTER
	var buttons := [["left", "LEFT"], ["right", "RIGHT"], ["reverse", "REVERSE"], ["brake", "BRAKE"], ["gas", "GAS"]]
	if selected_mode == "battle":
		buttons.append(["fire", "FIRE"])
	for item in buttons:
		var id: String = item[0]
		var control := Button.new()
		control.text = item[1]
		control.custom_minimum_size = Vector2(150, 88)
		control.focus_mode = Control.FOCUS_NONE
		control.add_theme_font_size_override("font_size", 22)
		control.button_down.connect(func():
			if not OS.has_feature("mobile"):
				held[id] = true
		)
		control.button_up.connect(func(): held.erase(id))
		controls.add_child(control)
		drive_buttons[id] = control
	# The toolbar is separate from the drive row so the latter can be removed on exit.

func spawn_vehicle() -> void:
	held.clear()
	touches.clear()
	if is_instance_valid(vehicle):
		world.remove_child(vehicle)
		vehicle.queue_free()
	if is_instance_valid(challenge):
		world.remove_child(challenge)
		challenge.queue_free()
	challenge = Challenge.new()
	world.add_child(challenge)
	challenge.setup(selected_mode)
	vehicle = Factory.create(model)
	vehicle.position = Vector3(0, 1.6, 0)
	world.add_child(vehicle)
	camera.position = vehicle.position + Vector3(0, 5, -9)
	camera.look_at(vehicle.position + Vector3.UP)

func active(id: String) -> bool:
	return held.has(id) or touches.values().has(id)

func _physics_process(_delta: float) -> void:
	if not driving or not is_instance_valid(vehicle):
		return
	var throttle := float(active("gas") or Input.is_physical_key_pressed(KEY_W) or Input.is_physical_key_pressed(KEY_UP)) - float(active("reverse") or Input.is_physical_key_pressed(KEY_S) or Input.is_physical_key_pressed(KEY_DOWN))
	var steer := float(active("left") or Input.is_physical_key_pressed(KEY_A) or Input.is_physical_key_pressed(KEY_LEFT)) - float(active("right") or Input.is_physical_key_pressed(KEY_D) or Input.is_physical_key_pressed(KEY_RIGHT))
	var braking := active("brake") or Input.is_physical_key_pressed(KEY_SPACE)
	var pads := Input.get_connected_joypads()
	if not pads.is_empty():
		var pad: int = pads[0]
		var axis := Input.get_joy_axis(pad, JOY_AXIS_LEFT_X)
		if absf(axis) > 0.16:
			steer = -axis
		var triggers := Input.get_joy_axis(pad, JOY_AXIS_TRIGGER_RIGHT) - Input.get_joy_axis(pad, JOY_AXIS_TRIGGER_LEFT)
		if absf(triggers) > 0.10:
			throttle = triggers
		braking = braking or Input.is_joy_button_pressed(pad, JOY_BUTTON_A)
	Factory.apply_input(vehicle, throttle, steer, braking)
	var firing := active("fire") or Input.is_physical_key_pressed(KEY_F)
	if not pads.is_empty():
		firing = firing or Input.is_joy_button_pressed(pads[0], JOY_BUTTON_RIGHT_SHOULDER)
	challenge.tick(_delta, vehicle, firing)
	if vehicle.position.y < -15.0:
		spawn_vehicle()

func _process(delta: float) -> void:
	if driving and is_instance_valid(vehicle):
		var forward := vehicle.global_basis.z
		forward.y = 0
		if forward.length_squared() < 0.01:
			forward = Vector3.BACK
		forward = forward.normalized()
		var target := vehicle.global_position + Vector3.UP * 1.0
		var desired := target - forward * 9.0 + Vector3.UP * 4.0
		camera.position = camera.position.lerp(desired, 1.0 - exp(-6.0 * delta))
		camera.look_at(target)
		telemetry.text = "%.1f km/h | %d FPS | %s" % [vehicle.linear_velocity.length() * 3.6, Engine.get_frames_per_second(), challenge.summary()]

func _input(event: InputEvent) -> void:
	if not driving:
		return
	if event is InputEventScreenTouch:
		if not event.pressed:
			touches.erase(event.index)
		else:
			track_touch(event.index, event.position)
	elif event is InputEventScreenDrag:
		track_touch(event.index, event.position)

func track_touch(index: int, point: Vector2) -> void:
	touches.erase(index)
	for id in drive_buttons:
		var control: Button = drive_buttons[id]
		if control.get_global_rect().has_point(point):
			touches[index] = id
			break

func _notification(what: int) -> void:
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT or what == NOTIFICATION_APPLICATION_PAUSED:
		held.clear()
		touches.clear()

func _unhandled_input(event: InputEvent) -> void:
	if driving or not is_instance_valid(cursor_node):
		return
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT and event.pressed:
		var origin := camera.project_ray_origin(event.position)
		var direction := camera.project_ray_normal(event.position)
		var hit: Variant = Plane(Vector3.UP, float(cursor.y)).intersects_ray(origin, direction)
		if hit is Vector3:
			var cell := Vector3i(roundi(hit.x), cursor.y, roundi(hit.z))
			if Blueprint.in_bounds(cell):
				cursor = cell
				cursor_node.position = Vector3(cursor)
				update_status()
