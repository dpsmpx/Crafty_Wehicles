extends RefCounted

const Paint=preload("res://scripts/domain/paint.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const MESH_CACHE_LIMIT := 256
static var box_cache: Dictionary = {}
static var cylinder_cache: Dictionary = {}

static func material(color: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.85
	return m

static func box(size: Vector3, color: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	var mesh: BoxMesh=box_cache.get(size)
	if mesh==null:
		mesh=BoxMesh.new()
		mesh.size=size
		if box_cache.size()<MESH_CACHE_LIMIT:
			box_cache[size]=mesh
	node.mesh = mesh
	node.material_override = material(color)
	return node

static func cylinder(radius: float, width: float, color: Color) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	var key:=Vector2(radius,width)
	var mesh: CylinderMesh=cylinder_cache.get(key)
	if mesh==null:
		mesh=CylinderMesh.new()
		mesh.top_radius=radius
		mesh.bottom_radius=radius
		mesh.height=width
		mesh.radial_segments=12
		mesh.rings=1
		if cylinder_cache.size()<MESH_CACHE_LIMIT:
			cylinder_cache[key]=mesh
	node.mesh = mesh
	node.material_override = material(color)
	node.rotation.z = PI / 2.0
	return node

static func part(kind: String,paint: int=0) -> Node3D:
	var node := Node3D.new()
	var color: Color = Paint.body_color(Catalog.TYPES[kind]["color"],paint)
	if Catalog.size_of(kind) != Vector3i.ONE:
		var block := box(Catalog.collision_size(kind), color)
		block.position = Catalog.local_center(kind)
		node.add_child(block)
		for point in Catalog.offsets(kind):
			var stud := box(Vector3(0.62, 0.10, 0.62), color.lightened(0.20))
			stud.position = Vector3(point) + Vector3.UP * 0.39
			node.add_child(stud)
	elif Catalog.is_wheel(kind):
		node.add_child(cylinder(0.49, 0.70, Catalog.TYPES[kind]["color"]))
		node.add_child(cylinder(0.24, 0.73, Paint.body_color(Color(0.75,0.79,0.79),paint)))
		# Contrasting spoke makes wheel orientation/rotation visible.
		node.add_child(box(Vector3(0.75, 0.13, 0.12), Color(0.24, 0.42, 0.5)))
		if Catalog.TYPES[kind].get("offroad",false):
			for i in range(4):
				var angle:=float(i)*TAU/4.0
				var tread:=box(Vector3(0.72,0.09,0.16),Color(0.11,0.12,0.10))
				tread.position=Vector3(0,cos(angle)*0.45,sin(angle)*0.45)
				tread.rotation.x=angle
				node.add_child(tread)
	else:
		node.add_child(box(Vector3(0.96, 0.70, 0.96), color))
		var cap := box(Vector3(0.69, 0.10, 0.66), color.lightened(0.20))
		cap.position.y = 0.39
		node.add_child(cap)
		var marker := box(Vector3(0.36, 0.10, 0.12), Color(0.85, 0.9, 0.9))
		marker.position = Vector3(0, 0.45, 0.29)
		node.add_child(marker)
		if kind in ["coupler", "trailer_hitch"]:
			var connector := box(Vector3(0.36, 0.22, 0.36), Color(0.82, 0.76, 0.48))
			connector.position.z = 0.52
			node.add_child(connector)
		if Catalog.TYPES[kind].get("weapon", false):
			var head := Node3D.new()
			head.name = "TurretHead"
			head.position.y = 0.40
			node.add_child(head)
			var emitter := box(Vector3(0.32, 0.32, 0.62), Color(0.25, 0.16, 0.35))
			emitter.position = Vector3(0, 0.14, 0.15)
			head.add_child(emitter)
			if kind == "rapid":
				emitter.scale = Vector3(0.7, 0.7, 1.3)
			elif kind == "heavy_pulse":
				emitter.scale = Vector3(1.5, 1.2, 1.2)
		if Catalog.TYPES[kind].has("actuator") or kind=="actuator_head":
			var fitting := box(Vector3(0.44,0.44,0.26), Color(0.78,0.82,0.85))
			fitting.position.z = 0.48
			node.add_child(fitting)
		if kind == "gripper":
			for x in [-0.30,0.30]:
				var jaw := box(Vector3(0.15,0.28,0.48), Color(0.78,0.72,0.56))
				jaw.position = Vector3(x,0.0,0.48)
				node.add_child(jaw)
		if kind == "winch":
			var drum := cylinder(0.25,0.65, Color(0.85,0.70,0.36))
			drum.position.y = 0.37
			node.add_child(drum)
		if Catalog.TYPES[kind].has("capacity"):
			for x in [-0.22,0.22]:
				var terminal := box(Vector3(0.14,0.13,0.17), Color(0.9,0.77,0.34) if x > 0 else Color(0.18,0.23,0.25))
				terminal.position = Vector3(x,0.49,0)
				node.add_child(terminal)
		if kind == "wire":
			var strip := box(Vector3(0.20,0.12,0.94), Color(0.95,0.62,0.23))
			strip.position.y = 0.46
			node.add_child(strip)
		if kind == "lamp":
			var glow := box(Vector3(0.63,0.16,0.63), Color(1.0,0.88,0.42))
			glow.name = "LampGlow"
			glow.position.y = 0.46
			var mat: StandardMaterial3D = glow.material_override
			mat.emission = Color(1.0,0.78,0.30)
			node.add_child(glow)
		if kind == "cargo":
			for x in [-0.28, 0.28]:
				var strap := box(Vector3(0.10, 0.79, 0.98), Color(0.30, 0.24, 0.15))
				strap.position.x = x
				node.add_child(strap)
		if kind == "cab":
			var window := box(Vector3(0.78, 0.32, 0.69), Color(0.10, 0.26, 0.34))
			window.position.y = 0.21
			window.position.z = 0.16
			node.add_child(window)
	return node
