extends RefCounted
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")

static func create(parent: Node3D, id: String) -> void:
	var quarry := id == "quarry"
	Ground.solid(parent,Vector3(12,-0.5,25),Vector3(140,1,150),Color(0.57,0.48,0.35) if quarry else Color(0.36,0.51,0.37))
	var previous := Vector3.ZERO
	for point in Tracks.TRACKS[id]["points"]:
		var target: Vector3 = point
		var offset := target - previous
		var road := Visuals.box(Vector3(8.0,0.025,offset.length()+2.0),Color(0.48,0.38,0.27) if quarry else Color(0.25,0.29,0.32))
		road.position = (target + previous) * 0.5 + Vector3.UP * 0.025
		road.rotation.y = atan2(offset.x,offset.z)
		road.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		parent.add_child(road)
		previous = target
	if quarry:
		# Low ramps, uneven track and staggered rock obstacles. Routes retain bypass space.
		Ground.solid(parent,Vector3(0,0.35,17),Vector3(6,0.45,5),Color(0.66,0.51,0.30),-0.12)
		Ground.solid(parent,Vector3(0,0.35,21),Vector3(6,0.45,4),Color(0.66,0.51,0.30),0.12)
		for z in [30,37,43,52]:
			Ground.solid(parent,Vector3(7 if z % 2 == 0 else 13,0.35,z),Vector3(2.1,0.7,2.0),Color(0.54,0.49,0.43))
		for x in [-3,3]:
			Ground.solid(parent,Vector3(x,0.25,58),Vector3(1.2,0.5,7),Color(0.62,0.51,0.37))
