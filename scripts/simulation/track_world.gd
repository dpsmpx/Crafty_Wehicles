extends RefCounted
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")

static func create(parent: Node3D, id: String) -> void:
	var quarry := id == "quarry"
	var marsh := id == "marsh"
	Ground.solid(parent,Vector3(12,-0.5,25),Vector3(140,1,150),Color(0.57,0.48,0.35) if quarry else Color(0.36,0.51,0.37),0,"gravel" if quarry else "grass")
	var previous := Vector3.ZERO
	var index := 0
	for point in Tracks.TRACKS[id]["points"]:
		var target: Vector3 = point
		var offset := target - previous
		var surface := "gravel" if quarry else ("mud" if marsh and index in [1,2,3] else ("gravel" if marsh else "asphalt"))
		var color := Color(0.48,0.38,0.27) if surface == "gravel" else (Color(0.32,0.23,0.16) if surface == "mud" else Color(0.25,0.29,0.32))
		Ground.solid(parent,(target+previous)*0.5+Vector3.UP*0.025,Vector3(8,0.05,offset.length()+2.0),color,0,surface,atan2(offset.x,offset.z))
		previous = target
		index += 1
	if quarry:
		Ground.solid(parent,Vector3(0,0.35,17),Vector3(6,0.45,5),Color(0.66,0.51,0.30),-0.12,"gravel")
		Ground.solid(parent,Vector3(0,0.35,21),Vector3(6,0.45,4),Color(0.66,0.51,0.30),0.12,"gravel")
		for z in [30,37,43,52]:
			Ground.solid(parent,Vector3(7 if z % 2 == 0 else 13,0.35,z),Vector3(2.1,0.7,2.0),Color(0.54,0.49,0.43),0,"gravel")
		for x in [-3,3]:
			Ground.solid(parent,Vector3(x,0.25,58),Vector3(1.2,0.5,7),Color(0.62,0.51,0.37),0,"gravel")
	if marsh:
		for x in [-3,3]:
			for z in [19,25,31]:
				Ground.solid(parent,Vector3(x,0.14,z),Vector3(1.6,0.28,2.4),Color(0.42,0.32,0.24),0,"mud")
		Ground.solid(parent,Vector3(12,0.18,49),Vector3(5.5,0.36,7),Color(0.58,0.48,0.34),0,"gravel")
