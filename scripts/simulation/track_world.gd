extends RefCounted
const Ground = preload("res://scripts/simulation/test_ground.gd")
const Visuals = preload("res://scripts/ui/part_visuals.gd")
const Tracks = preload("res://scripts/domain/tracks.gd")

static func create(parent: Node3D, id: String) -> void:
	var quarry := id == "quarry"
	var marsh := id == "marsh"
	var ice := id == "ice_slalom"
	var hill := id == "hill_proving_ground"
	Ground.solid(parent,Vector3(12,-0.5,25),Vector3(140,1,150),Color(0.57,0.48,0.35) if quarry else Color(0.36,0.51,0.37),0,"gravel" if quarry else "grass")
	var previous := Vector3.ZERO
	var index := 0
	for point in Tracks.TRACKS[id]["points"]:
		var target: Vector3 = point
		var offset := target - previous
		var surface := "ice" if ice else ("gravel" if quarry or hill else ("mud" if marsh and index in [1,2,3] else ("gravel" if marsh else "asphalt")))
		var color := Color(0.65,0.82,0.90) if ice else (Color(0.48,0.38,0.27) if surface == "gravel" else (Color(0.32,0.23,0.16) if surface == "mud" else Color(0.25,0.29,0.32)))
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

	if ice:
		# Wide physical ice field, not just colored road segments.
		Ground.solid(parent,Vector3(0,0.08,38),Vector3(24,0.12,70),Color(0.63,0.79,0.88),0,"ice")
		for i in range(3):
			var x: float=4.5 if i%2==0 else -4.5
			Ground.solid(parent,Vector3(x,0.45,22+i*12),Vector3(10,0.6,1.2),Color(0.86,0.55,0.24),0,"ice")
	if id=="ridge_bridge":
		create_bridge(parent)
	if id=="precision_yard":
		create_yard(parent)
	if id=="freight_terminal":
		create_terminal(parent)
	if hill:
		create_hill(parent)

static func create_bridge(parent: Node3D) -> void:
	var deck_color:=Color(0.56,0.52,0.43)
	# Top surface rises 2 m over 12 m. Overlap ramp/deck seams.
	var angle:=atan2(2.0,12.0)
	var slope_length:=sqrt(148.0)
	Ground.solid(parent,Vector3(0,0.83,20),Vector3(6.6,0.35,slope_length+0.12),deck_color,-angle,"gravel")
	Ground.solid(parent,Vector3(0,1.825,35),Vector3(6.6,0.35,18.1),deck_color,0,"gravel")
	Ground.solid(parent,Vector3(0,0.83,50),Vector3(6.6,0.35,slope_length+0.12),deck_color,angle,"gravel")
	for x in [-3.15,3.15]:
		Ground.solid(parent,Vector3(x,2.13,35),Vector3(0.24,0.26,18),Color(0.85,0.63,0.27),0,"gravel")
	for z in [29,41]:
		for x in [-2.7,2.7]:
			Ground.solid(parent,Vector3(x,0.8,z),Vector3(0.7,1.6,0.9),Color(0.39,0.40,0.42),0,"gravel")

static func create_yard(parent: Node3D) -> void:
	var barrier:=Color(0.78,0.50,0.23)
	for x in [-14.0,14.0]:
		Ground.solid(parent,Vector3(x,0.55,34),Vector3(0.7,1.1,45),barrier)
	for z in [16.0,27.0,42.0]:
		Ground.solid(parent,Vector3(0,0.55,z),Vector3(4,1.1,2),barrier)
	for center in [Vector3(10,0,34),Vector3(0,0,60)]:
		for x in [-3.0,3.0]:
			Ground.solid(parent,center+Vector3(x,0.3,0),Vector3(0.25,0.6,5.5),barrier)
		var marking:=Visuals.box(Vector3(4.5,0.025,5.0),Color(0.30,0.47,0.42))
		marking.position=center+Vector3.UP*0.085
		parent.add_child(marking)

static func create_terminal(parent: Node3D) -> void:
	var concrete:=Color(0.35,0.40,0.43)
	var barrier:=Color(0.88,0.57,0.22)
	# Wide apron and two open-ended loading lanes.
	Ground.solid(parent,Vector3(0,0.07,32),Vector3(36,0.10,52),concrete,0,"asphalt")
	for x in [-18.0,18.0]:
		Ground.solid(parent,Vector3(x,0.65,32),Vector3(0.8,1.3,52),barrier)
	for center in [Vector3(10,0,38),Vector3(-10,0,22)]:
		for x in [-3.6,3.6]:
			Ground.solid(parent,center+Vector3(x,0.38,0),Vector3(0.35,0.6,7.0),barrier)
		var paint:=Visuals.box(Vector3(5.6,0.02,6.6),Color(0.25,0.48,0.42))
		paint.position=center+Vector3.UP*0.14
		parent.add_child(paint)
	# Offset islands leave a generous central turning area.
	for center in [Vector3(-5,0,12),Vector3(0,0,32),Vector3(9,0,51)]:
		Ground.solid(parent,center+Vector3.UP*0.45,Vector3(3.0,0.75,3.0),barrier)

static func create_hill(parent: Node3D) -> void:
	var stone:=Color(0.52,0.46,0.34)
	# Three metres of rise over eighteen metres; continuous sloped surfaces.
	var angle:=atan2(3.0,18.0)
	var length:=sqrt(333.0)
	Ground.solid(parent,Vector3(0,1.31,20),Vector3(9.0,0.4,length+0.15),stone,-angle,"gravel")
	Ground.solid(parent,Vector3(0,2.8,35),Vector3(9.0,0.4,12.15),stone,0,"gravel")
	Ground.solid(parent,Vector3(0,1.31,50),Vector3(9.0,0.4,length+0.15),stone,angle,"gravel")
	for x in [-4.3,4.3]:
		Ground.solid(parent,Vector3(x,3.12,35),Vector3(0.28,0.24,12),Color(0.85,0.65,0.31),0,"gravel")
	# Alternating shallow bumps and an open mud patch after descent.
	Ground.solid(parent,Vector3(5,0.08,65),Vector3(20,0.12,12),Color(0.34,0.25,0.19),0,"mud")
	for i in range(4):
		var x: float=4.0 if i%2==0 else -2.0
		Ground.solid(parent,Vector3(x,0.19,68+i*3),Vector3(3.5,0.32,1.6),stone,0,"gravel")
