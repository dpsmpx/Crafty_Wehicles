extends RefCounted
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")
const Career=preload("res://scripts/domain/career.gd")
const Orientation=preload("res://scripts/domain/orientation.gd")
const Connections=preload("res://scripts/domain/connections.gd")
const SPECS={
	"starter":{"name":"Starter","category":"road","mode":"sandbox","track":"circuit","description":"Basic four-wheel chassis."},
	"trailer":{"name":"Trailer demo","category":"freight","mode":"cargo","track":"circuit","description":"Single-axle trailer with fixed cargo."},
	"battle":{"name":"Battle demo","category":"combat","mode":"arena","track":"circuit","description":"Armored vehicle with tracking turret."},
	"electric":{"name":"Electric demo","category":"engineering","mode":"sandbox","track":"circuit","description":"Electric drive, switch, generator and lamp."},
	"lift":{"name":"Lift demo","category":"engineering","mode":"sandbox","track":"circuit","description":"Powered vertical lift carrying a platform."},
	"freight":{"name":"Freight demo","category":"freight","mode":"freight","track":"circuit","description":"Gripper and winch for loose cargo."},
	"convoy":{"name":"Convoy demo","category":"freight","mode":"convoy","track":"circuit","description":"Truck and trailer with two cargo decks."},
	"logic":{"name":"Logic demo","category":"engineering","mode":"sandbox","track":"circuit","description":"Timer-controlled powered lift."},
	"brake":{"name":"Brake demo","category":"engineering","mode":"sandbox","track":"circuit","description":"Distance sensor and comparator control braking."},
	"sprint":{"name":"Sprint racer","category":"road","mode":"race","track":"sprint","description":"Twin motors on a simple racing chassis."},
	"rover":{"name":"Six-wheel rover","category":"road","mode":"track","track":"marsh","description":"Six wheels and twin motors for rough terrain."},
	"hauler":{"name":"Heavy hauler","category":"freight","mode":"cargo","track":"circuit","description":"Four-wheel trailer with two fixed cargo modules."},
	"siege":{"name":"Heavy assault","category":"combat","mode":"arena","track":"circuit","description":"Heavy pulse, rapid weapon and armor."},
	"crane":{"name":"Rotating crane","category":"engineering","mode":"sandbox","track":"circuit","description":"Powered servo rotates an elevated boom."},
	"recovery":{"name":"Recovery truck","category":"freight","mode":"freight","track":"circuit","description":"Twin winches and generator for recovery work."},
	"electric_hauler":{"name":"Electric hauler","category":"engineering","mode":"track","track":"marsh","description":"Heavy electric drive with large battery and generator."},
	"charge_indicator":{"name":"Charge indicator","category":"engineering","mode":"sandbox","track":"circuit","description":"Charge sensor and comparator control a warning lamp."}
}
const CATEGORIES:=["all","road","freight","combat","engineering"]

static func create(id: String):
	if not SPECS.has(id):
		return null
	var model=Blueprint.new()
	model.starter()
	match id:
		"starter":
			pass
		"trailer":
			if not model.add(Vector3i(0,0,-2), "coupler", 2):
				return null
			if not model.add(Vector3i(0,0,-3), "trailer_hitch", 0):
				return null
			if not model.add(Vector3i(0,0,-5), "platform", 0):
				return null
			if not model.add(Vector3i(-2,0,-5), "wheel_free"):
				return null
			if not model.add(Vector3i(2,0,-5), "wheel_free"):
				return null
			if not model.add(Vector3i(0,1,-5), "cargo"):
				return null
		"battle":
			if not model.add(Vector3i(0,1,1), "turret"):
				return null
			if not model.add(Vector3i(-1,1,1), "armor"):
				return null
			if not model.add(Vector3i(1,1,1), "armor"):
				return null
		"electric":
			if not model.remove(Vector3i(0,1,-1)):
				return null
			if not model.add(Vector3i(0,1,-1), "electric_motor"):
				return null
			if not model.add(Vector3i(-1,1,-1), "switch"):
				return null
			if not model.add(Vector3i(-1,1,0), "battery"):
				return null
			if not model.add(Vector3i(-1,1,1), "generator"):
				return null
			if not model.add(Vector3i(0,1,1), "wire"):
				return null
			if not model.add(Vector3i(1,1,1), "lamp"):
				return null
		"lift":
			var up := Orientation.turn(0, Vector3.RIGHT, -1)
			var down := Orientation.turn(0, Vector3.RIGHT, 1)
			if not model.add(Vector3i(0,1,1), "piston", up):
				return null
			if not model.add(Vector3i(0,2,1), "actuator_head", down):
				return null
			if not model.add(Vector3i(0,3,1), "platform", 0):
				return null
			if not model.add(Vector3i(0,4,1), "cargo"):
				return null
			if not model.add(Vector3i(-1,1,1), "battery"):
				return null
			if not model.add(Vector3i(-1,1,0), "generator"):
				return null
		"freight":
			if not model.add(Vector3i(0,1,1), "gripper"):
				return null
			if not model.add(Vector3i(1,1,1), "winch"):
				return null
			if not model.add(Vector3i(-1,1,1), "battery"):
				return null
			if not model.add(Vector3i(-1,1,0), "generator"):
				return null
		"convoy":
			if not model.add(Vector3i(0,0,2),"platform"):
				return null
			if not model.add(Vector3i(0,0,-2),"coupler",2):
				return null
			if not model.add(Vector3i(0,0,-3),"trailer_hitch",0):
				return null
			if not model.add(Vector3i(0,0,-5),"platform"):
				return null
			if not model.add(Vector3i(-2,0,-5),"wheel_free"):
				return null
			if not model.add(Vector3i(2,0,-5),"wheel_free"):
				return null
			if not model.add(Vector3i(1,1,1),"gripper"):
				return null
			if not model.add(Vector3i(0,1,1),"winch"):
				return null
			if not model.add(Vector3i(-1,1,1),"battery"):
				return null
			if not model.add(Vector3i(-1,1,0),"generator"):
				return null
		"logic":
			var up := Orientation.turn(0, Vector3.RIGHT, -1)
			var down := Orientation.turn(0, Vector3.RIGHT, 1)
			if not model.add(Vector3i(0,1,1), "piston", up):
				return null
			if not model.add(Vector3i(0,2,1), "actuator_head", down):
				return null
			if not model.add(Vector3i(0,3,1), "block"):
				return null
			if not model.add(Vector3i(-1,1,1), "battery"):
				return null
			if not model.add(Vector3i(-1,1,0), "logic_input"):
				return null
			if not model.add(Vector3i(-1,1,-1), "logic_timer"):
				return null
			if not model.configure_logic(Vector3i(-1,1,0), {"a":1,"out":1}):
				return null
			if not model.configure_logic(Vector3i(-1,1,-1), {"a":1,"out":2,"threshold":0.2}):
				return null
			if not model.configure_logic(Vector3i(0,1,1), {"a":2}):
				return null
		"brake":
			if not model.add(Vector3i(0,1,1), "sensor_distance"):
				return null
			if not model.add(Vector3i(-1,1,1), "battery"):
				return null
			if not model.add(Vector3i(-1,1,0), "logic_compare"):
				return null
			if not model.configure_logic(Vector3i(0,1,1), {"out":1}):
				return null
			if not model.configure_logic(Vector3i(-1,1,0), {"a":1,"out":2,"threshold":0.65}):
				return null
			if not model.configure_logic(Vector3i(0,1,0), {"b":2}):
				return null
		"sprint":
			if not model.add(Vector3i(1,1,-1),"motor"):
				return null
		"rover":
			for x in [-2,2]:
				if not model.remove(Vector3i(x,0,1)) or not model.add(Vector3i(x,0,1),"wheel_offroad_steer"):
					return null
				if not model.remove(Vector3i(x,0,-1)) or not model.add(Vector3i(x,0,-1),"wheel_offroad_drive"):
					return null
			if not model.add(Vector3i(-2,0,0),"wheel_offroad_drive"):
				return null
			if not model.add(Vector3i(2,0,0),"wheel_offroad_drive"):
				return null
			if not model.add(Vector3i(1,1,-1),"motor"):
				return null
		"hauler":
			if not model.remove(Vector3i(0,1,-1)) or not model.add(Vector3i(0,1,-1),"motor_heavy"):
				return null
			if not model.add(Vector3i(0,0,-2),"coupler",2):
				return null
			if not model.add(Vector3i(0,0,-3),"trailer_hitch"):
				return null
			if not model.add(Vector3i(0,0,-5),"platform"):
				return null
			if not model.add(Vector3i(-2,0,-5),"wheel_free"):
				return null
			if not model.add(Vector3i(2,0,-5),"wheel_free"):
				return null
			if not model.add(Vector3i(-2,0,-4),"wheel_free"):
				return null
			if not model.add(Vector3i(2,0,-4),"wheel_free"):
				return null
			if not model.add(Vector3i(0,1,-5),"cargo"):
				return null
			if not model.add(Vector3i(0,1,-4),"cargo"):
				return null
			if not model.add(Vector3i(1,1,-1),"motor"):
				return null
		"siege":
			if not model.add(Vector3i(0,1,1),"heavy_pulse"):
				return null
			if not model.add(Vector3i(1,1,1),"rapid"):
				return null
			if not model.add(Vector3i(-1,1,1),"armor"):
				return null
			if not model.add(Vector3i(-1,1,0),"armor"):
				return null
			if not model.add(Vector3i(1,1,0),"armor"):
				return null
			if not model.add(Vector3i(1,1,-1),"motor"):
				return null
		"crane":
			if not model.add(Vector3i(0,1,1),"servo",Orientation.turn(0,Vector3.RIGHT,-1)):
				return null
			if not model.add(Vector3i(0,2,1),"actuator_head",Orientation.turn(0,Vector3.RIGHT,1)):
				return null
			if not model.add(Vector3i(0,3,1),"beam_3"):
				return null
			if not model.add(Vector3i(-1,1,1),"battery"):
				return null
			if not model.add(Vector3i(-1,1,0),"generator"):
				return null
		"recovery":
			if not model.add(Vector3i(0,1,1),"winch"):
				return null
			if not model.add(Vector3i(1,1,1),"winch"):
				return null
			if not model.add(Vector3i(-1,1,1),"battery"):
				return null
			if not model.add(Vector3i(-1,1,0),"generator"):
				return null
			if not model.add(Vector3i(1,1,-1),"motor"):
				return null
		"electric_hauler":
			if not model.remove(Vector3i(0,1,-1)) or not model.add(Vector3i(0,1,-1),"electric_motor_heavy"):
				return null
			if not model.add(Vector3i(-1,1,-1),"battery_large") or not model.add(Vector3i(-1,1,0),"generator_heavy"):
				return null
			if not model.add(Vector3i(-1,1,1),"wire") or not model.add(Vector3i(0,1,1),"lamp"):
				return null
		"charge_indicator":
			if not model.add(Vector3i(-1,1,-1),"battery_light") or not model.add(Vector3i(-1,1,0),"sensor_charge") or not model.add(Vector3i(-1,1,1),"logic_compare") or not model.add(Vector3i(0,1,1),"logic_not") or not model.add(Vector3i(1,1,1),"lamp"):
				return null
			if not model.configure_logic(Vector3i(-1,1,0),{"out":1}) or not model.configure_logic(Vector3i(-1,1,1),{"a":1,"out":2,"threshold":0.25}) or not model.configure_logic(Vector3i(0,1,1),{"a":2,"out":3}) or not model.configure_logic(Vector3i(1,1,1),{"a":3}):
				return null
	if not model.drive_error().is_empty():
		return null
	return model

static func describe(model) -> Dictionary:
	var mass:=0.0
	var power:=0.0
	var wheels:=0
	var required:=0
	for part in model.parts.values():
		var kind: String=part["kind"]
		mass+=float(Catalog.TYPES[kind]["mass"])
		power+=float(Catalog.TYPES[kind].get("power",0))
		wheels+=int(Catalog.is_wheel(kind))
		required=maxi(required,Career.required(kind))
	return {"parts":model.parts.size(),"mass":mass,"power":power,"wheels":wheels,"groups":Connections.plan(model).get("groups",[]).size(),"stars":required}

static func permitted(id: String, stars: int, career: bool) -> bool:
	var model=create(id)
	if model==null:
		return false
	var spec: Dictionary=SPECS[id]
	return Career.locked_part(model,stars,career).is_empty() and (not career or spec["mode"] not in ["race","track"] or stars>=Career.track_requirement(spec["track"]))
