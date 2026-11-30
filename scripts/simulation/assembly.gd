extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Connections = preload("res://scripts/domain/connections.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")

var bodies: Array[VehicleBody3D] = []
var joints: Array[PinJoint3D] = []
var driver: VehicleBody3D

func setup(model, spawn: Vector3) -> bool:
	var plan := Connections.plan(model)
	if not plan.get("error", "").is_empty():
		return false
	for group in plan["groups"]:
		var subset = Blueprint.new()
		var payload: Dictionary = model.encode()
		var selected: Array = []
		for row in payload["parts"]:
			var cell := Vector3i(row["cell"][0], row["cell"][1], row["cell"][2])
			if group.has(cell):
				selected.append(row)
		payload["parts"] = selected
		if not subset.decode(payload):
			return false
		var body := Factory.create(subset)
		body.position = spawn
		add_child(body)
		bodies.append(body)
	driver = bodies[plan["root"]]
	for link in plan["links"]:
		var joint := PinJoint3D.new()
		joint.position = spawn + link["pivot"]
		add_child(joint)
		joint.exclude_nodes_from_collision = true
		joint.node_a = joint.get_path_to(bodies[link["a"]])
		joint.node_b = joint.get_path_to(bodies[link["b"]])
		joints.append(joint)
	return true

func apply_input(throttle: float, steer: float, braking: bool) -> void:
	Factory.apply_input(driver, throttle, steer, braking)
	for body in bodies:
		if body != driver:
			Factory.apply_input(body, 0, 0, braking)

func cargo_bodies() -> Array[VehicleBody3D]:
	var result: Array[VehicleBody3D] = []
	for body in bodies:
		if float(body.get_meta("cargo_mass", 0.0)) > 0:
			result.append(body)
	return result
