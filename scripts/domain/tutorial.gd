extends RefCounted
const Orientation = preload("res://scripts/domain/orientation.gd")
const PATH := "user://tutorial.cfg"
const LESSONS := [
	{"id":"build","title":"Build a vehicle","build":"Install the missing drive wheel at the highlighted cell, then press Test.","drive":"Drive forward at least 5 m, then brake to a stop.","kind":"wheel_drive","cell":Vector3i(2,0,-1)},
	{"id":"trailer","title":"Trailer connections","build":"Install the missing trailer wheel and press Test.","drive":"Stop, release the hitch, then reconnect it while aligned.","kind":"wheel_free","cell":Vector3i(2,0,-5)},
	{"id":"energy","title":"Electric circuits","build":"Add the missing switch between battery and electric motor.","drive":"Switch power off, then on, and drive using the electric motor.","kind":"switch","cell":Vector3i(-1,1,-1)},
	{"id":"lift","title":"Powered mechanisms","build":"Install a battery next to the piston and press Test.","drive":"Use Move + until the piston physically extends at least 0.25 m.","kind":"battery","cell":Vector3i(-1,1,1)},
	{"id":"logic","title":"Logic automation","build":"Select the timer, open Logic settings and set output channel 2, then press Test.","drive":"Select channel 1 and turn Signal on. Wait for the timer and piston movement.","kind":"logic_timer","cell":Vector3i(-1,1,-1)},
	{"id":"freight","title":"Cargo handling","build":"Install a battery next to the gripper and press Test.","drive":"Approach crate 1, attach it with the gripper, move it at least 2 m and release it.","kind":"battery","cell":Vector3i(-1,1,1)}
]
var completed: Dictionary = {}
var lesson := -1
var stage := 0
var passed := false
var origin := Vector3.ZERO
var captured := Vector3.ZERO
var distance := 0.0

func active() -> bool:
	return lesson >= 0

func load_progress(path: String = PATH) -> void:
	var cfg := ConfigFile.new()
	completed.clear()
	if cfg.load(path) == OK:
		for data in LESSONS:
			if cfg.get_value("lessons",data["id"],false) == true:
				completed[data["id"]] = true

func save_progress(path: String = PATH) -> bool:
	var cfg := ConfigFile.new()
	for id in completed:
		cfg.set_value("lessons",id,true)
	var temp := path+".tmp"
	if cfg.save(temp) != OK:
		return false
	return DirAccess.rename_absolute(ProjectSettings.globalize_path(temp),ProjectSettings.globalize_path(path)) == OK

func prepare(model, index: int) -> bool:
	if index < 0 or index >= LESSONS.size():
		return false
	lesson = index
	passed = false
	stage = 0
	model.starter()
	match LESSONS[index]["id"]:
		"build":
			model.remove(Vector3i(2,0,-1))
		"trailer":
			model.add(Vector3i(0,0,-2),"coupler",2)
			model.add(Vector3i(0,0,-3),"trailer_hitch")
			model.add(Vector3i(0,0,-5),"platform")
			model.add(Vector3i(-2,0,-5),"wheel_free")
		"energy":
			model.remove(Vector3i(0,1,-1))
			model.add(Vector3i(0,1,-1),"electric_motor")
			model.add(Vector3i(-1,1,0),"battery")
		"lift","logic":
			model.add(Vector3i(0,1,1),"piston",Orientation.turn(0,Vector3.RIGHT,-1))
			model.add(Vector3i(0,2,1),"actuator_head",Orientation.turn(0,Vector3.RIGHT,1))
			model.add(Vector3i(0,3,1),"block")
			if index == 4:
				model.add(Vector3i(-1,1,1),"battery")
				model.add(Vector3i(-1,1,0),"logic_input")
				model.add(Vector3i(-1,1,-1),"logic_timer")
				model.configure_logic(Vector3i(-1,1,0),{"a":1,"out":1})
				model.configure_logic(Vector3i(-1,1,-1),{"a":1,"out":0,"threshold":0.1})
				model.configure_logic(Vector3i(0,1,1),{"a":2})
		"freight":
			model.add(Vector3i(0,1,1),"gripper")
	return true

func build_ready(model) -> bool:
	if not active():
		return false
	var data: Dictionary = LESSONS[lesson]
	var part: Dictionary = model.parts.get(data["cell"],{})
	if part.get("kind","") != data["kind"] or not model.drive_error().is_empty():
		return false
	if lesson == 4:
		return part.get("logic",{}).get("out",0)==2
	return true

func mode() -> String:
	return "freight" if lesson == 5 else "sandbox"

func begin_drive(car) -> void:
	stage = 0
	distance = 0
	origin = car.driver.global_position
	captured = Vector3.ZERO

func observe(car, freight: Node3D, delta: float) -> bool:
	if not active() or passed or car.combat_disabled():
		return false
	var body: VehicleBody3D = car.driver
	var offset := body.global_position-origin
	offset.y = 0
	var speed := body.linear_velocity.length()
	match lesson:
		0:
			if stage == 0 and offset.length() >= 5.0 and car.effective_throttle > 0.1:
				stage = 1
			if stage == 1 and car.effective_braking and speed < 0.6:
				return finish()
		1:
			for link in car.link_states:
				if link["type"] == "hitch":
					if stage == 0 and link["broken"] and link["manual"]:
						stage = 1
					if stage == 1 and not link["broken"]:
						return finish()
		2:
			if stage == 0 and not car.energy.enabled and is_zero_approx(float(body.get_meta("drive_power",0.0))) and car.effective_throttle > 0.1:
				stage = 1
				origin = body.global_position
			if stage == 1 and car.energy.enabled and float(body.get_meta("drive_power",0.0))>0 and car.effective_throttle>0.1 and offset.length()>=2.0:
				return finish()
		3,4:
			for link in car.actuators():
				if not link["broken"] and float(link["position"]) >= 0.25 and (lesson==3 or car.automation.read(2)>=0.5):
					return finish()
		5:
			if not is_instance_valid(freight):
				return false
			if stage == 0 and not freight.active.is_empty():
				captured = freight.crate.global_position
				stage = 1
			if stage == 1 and not freight.active.is_empty() and freight.crate.global_position.distance_to(captured)>=2.0:
				stage = 2
			if stage == 2 and freight.active.is_empty() and freight.integrity>0:
				return finish()
	return false

func finish() -> bool:
	if not active() or passed:
		return false
	passed = true
	completed[LESSONS[lesson]["id"]] = true
	return true
