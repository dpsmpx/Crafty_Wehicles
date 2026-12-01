extends SceneTree
const Catalog=preload("res://scripts/domain/catalog.gd")
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Factory=preload("res://scripts/simulation/vehicle_factory.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Browser=preload("res://scripts/domain/catalog_browser.gd")
const Protocol=preload("res://scripts/network/protocol.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(Catalog.TYPES.size()>=49,"expanded catalog")
	check(Catalog.durability("light_block")<Catalog.durability("block") and Catalog.durability("reinforced_block")>Catalog.durability("block"),"structural tradeoff")
	check(Catalog.offsets("beam_5").size()==5 and Catalog.offsets("crossbeam_3").size()==3,"long footprints")
	check(Catalog.surface_grip("wheel_offroad_drive","mud",0.95)>0.95 and Catalog.surface_grip("wheel_offroad_drive","asphalt",2.5)<2.5,"surface tradeoff")
	check(Browser.category("motor_heavy")=="drive","motor category")
	var model=Blueprint.new()
	model.starter()
	model.remove(Vector3i(0,1,-1))
	check(model.add(Vector3i(0,1,-1),"motor_heavy"),"heavy motor")
	for x in [-2,2]:
		model.remove(Vector3i(x,0,-1))
		check(model.add(Vector3i(x,0,-1),"wheel_offroad_drive"),"off-road drive")
		model.remove(Vector3i(x,0,1))
		check(model.add(Vector3i(x,0,1),"wheel_offroad_steer"),"off-road steer")
	check(model.add(Vector3i(0,1,1),"light_block") and model.add(Vector3i(1,1,1),"reinforced_block"),"structural components")
	check(model.drive_error().is_empty(),"valid expanded vehicle")
	check(Protocol.decode_blueprint(JSON.stringify(model.encode()))==model.encode(),"network canonical types")
	var car:=Assembly.new()
	root.add_child(car)
	check(car.setup(model,Vector3(0,3,0)),"physical assembly")
	if not is_instance_valid(car.driver):
		quit(1)
		return
	car.driver.freeze=true
	car.apply_input(1,0,false,1.0/60)
	check(is_equal_approx(car.driver.engine_force,1250.0),"heavy motor force")
	for entry in car.driver.get_meta("runtime_parts").values():
		var wheel:VehicleWheel3D=entry.get("wheel")
		if is_instance_valid(wheel):
			check(is_equal_approx(wheel.suspension_travel,0.34) and is_equal_approx(wheel.suspension_stiffness,23.0),"physical suspension parameters")
	var motor:int=model.parts[Vector3i(0,1,-1)]["id"]
	car.hit_part(car.driver,motor,10000.0)
	car.apply_input(1,0,false,1.0/60)
	check(is_zero_approx(car.driver.engine_force),"motor damage")
	var beam_model=Blueprint.new()
	check(beam_model.add(Vector3i.ZERO,"beam_5") and not beam_model.add(Vector3i(0,0,4),"block"),"five cell occupancy")
	var body:=Factory.create(beam_model)
	check(is_equal_approx(body.center_of_mass.z,2.0),"long beam center")
	body.free()
	car.queue_free()
	print("Expanded parts failures: ",failures)
	quit(0 if failures==0 else 1)
