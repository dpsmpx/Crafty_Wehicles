extends RefCounted

const Visuals = preload("res://scripts/ui/part_visuals.gd")

static func solid(parent: Node3D, pos: Vector3, size: Vector3, color: Color, tilt: float = 0.0, surface: String = "asphalt", yaw: float = 0.0) -> void:
	var body := StaticBody3D.new()
	body.position = pos
	body.rotation = Vector3(tilt,yaw,0)
	body.set_meta("surface",surface)
	var material := PhysicsMaterial.new()
	material.friction = {"asphalt":0.9,"grass":0.65,"gravel":0.55,"mud":0.4,"ice":0.08}.get(surface,0.9)
	body.physics_material_override = material
	var shape := BoxShape3D.new()
	shape.size = size
	var collision := CollisionShape3D.new()
	collision.shape = shape
	body.add_child(collision)
	var mesh:=Visuals.box(size,color)
	# Large flat ground surfaces receive shadows but need not cast them.
	if size.y<=1.0 and size.x>=6.0 and size.z>=6.0 and is_zero_approx(tilt):
		mesh.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	body.add_child(mesh)
	parent.add_child(body)

static func create(parent: Node3D) -> void:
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
