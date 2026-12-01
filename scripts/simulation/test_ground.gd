extends RefCounted

const Visuals = preload("res://scripts/ui/part_visuals.gd")
const StaticBatch=preload("res://scripts/ui/static_geometry_batch.gd")
static var shape_cache: Dictionary={}
static var friction_cache: Dictionary={}

static func box_shape(size: Vector3) -> BoxShape3D:
	# Immutable resources; no changes to collision geometry.
	if shape_cache.has(size):
		return shape_cache[size]
	var shape:=BoxShape3D.new()
	shape.size=size
	if shape_cache.size()<512:
		shape_cache[size]=shape
	return shape

static func surface_material(surface: String) -> PhysicsMaterial:
	if friction_cache.has(surface):
		return friction_cache[surface]
	var material:=PhysicsMaterial.new()
	material.friction={"asphalt":0.9,"grass":0.65,"gravel":0.55,"mud":0.4,"ice":0.08}.get(surface,0.9)
	if friction_cache.size()<32:
		friction_cache[surface]=material
	return material

static func solid(parent: Node3D, pos: Vector3, size: Vector3, color: Color, tilt: float = 0.0, surface: String = "asphalt", yaw: float = 0.0) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	body.rotation = Vector3(tilt,yaw,0)
	body.set_meta("surface",surface)
	body.physics_material_override=surface_material(surface)
	var collision:=CollisionShape3D.new()
	collision.shape=box_shape(size)
	body.add_child(collision)
	var mesh:=Visuals.box(size,color)
	body.add_child(mesh)
	parent.add_child(body)

static func create(parent: Node3D, batch_visuals: bool=true) -> void:
	solid(parent, Vector3(0, -0.5, 0), Vector3(100, 1, 100), Color(0.37, 0.49, 0.42), 0.0, "grass")
	solid(parent, Vector3(0, 0.01, 0), Vector3(10, 0.02, 65), Color(0.28, 0.33, 0.35))
	for z in range(-28, 29, 7):
		var mark := Visuals.box(Vector3(0.15, 0.015, 2.8), Color(0.9, 0.86, 0.65))
		mark.position = Vector3(0, 0.035, z)
		parent.add_child(mark)
	solid(parent, Vector3(0, 0.65, 22), Vector3(7, 0.35, 5), Color(0.72, 0.52, 0.28), -0.23, "gravel")
	for x in [-7, 7]:
		for z in [12, 18, 26]:
			solid(parent, Vector3(x, 0.4, z), Vector3(2.5, 0.8, 2.0), Color(0.68, 0.48, 0.28))

	# Dedicated surface patches at the side of the proving ground.
	solid(parent,Vector3(-17,0.035,12),Vector3(8,0.07,16),Color(0.54,0.49,0.41),0,"gravel")
	solid(parent,Vector3(17,0.035,12),Vector3(8,0.07,16),Color(0.35,0.25,0.18),0,"mud")
	solid(parent,Vector3(17,0.035,32),Vector3(8,0.07,12),Color(0.66,0.83,0.90),0,"ice")
	if batch_visuals:
		StaticBatch.batch_ground(parent)
