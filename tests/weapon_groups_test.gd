extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Weapons=preload("res://scripts/simulation/weapons.gd")
const Shared=preload("res://scripts/network/shared_build.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	var model=Blueprint.new()
	model.starter()
	var a:=Vector3i(0,1,1)
	var b:=Vector3i(1,1,1)
	var battery:=Vector3i(-1,1,1)
	model.add(a,"pulse")
	model.add(b,"rapid")
	model.add(battery,"battery")
	check(model.configure_weapon(a,{"group":2,"powered":true}),"powered group")
	check(model.configure_weapon(b,{"group":3,"powered":false}),"independent group")
	check(not model.configure_weapon(Vector3i.ZERO,{"group":1,"powered":true}),"reject nonweapon")
	var copy=Blueprint.new()
	check(copy.decode(JSON.parse_string(JSON.stringify(model.encode()))) and copy.encode()==model.encode(),"schema roundtrip")
	var shared=Shared.new()
	shared.setup(model.encode())
	var part:int=model.parts[a]["id"]
	check(shared.apply(1,JSON.stringify({"type":"weapon_config","cell":[0,1,1],"part":part,"config":{"group":4,"powered":true}}),false),"shared weapon assignment")
	var car:=Assembly.new()
	root.add_child(car)
	check(car.setup(model,Vector3(0,3,0)),"assembly")
	car.driver.freeze=true
	var guns:=Weapons.new()
	root.add_child(guns)
	guns.register_assembly(car)
	car.step_energy(0,0.1)
	var battery_id:int=model.parts[battery]["id"]
	car.energy.charge[battery_id]=4.0
	var aim:=Vector3(0,4,30)
	await physics_frame
	guns.fire_assembly(car,[],[],aim,0.1,true,2)
	check(guns.shots==0 and car.energy.charge[battery_id]==4.0,"insufficient charge consumes nothing")
	car.energy.charge[battery_id]=20.0
	guns.fire_assembly(car,[],[],aim,0.1,true,2)
	check(guns.shots==1 and car.energy.charge[battery_id]==15.0,"powered shot spends charge")
	check(guns.group_status(car,3)["ammo"]==18,"other group untouched")
	for i in range(12):
		guns.fire_assembly(car,[],[],aim,0.15,true,3)
		guns.advance(0.15)
	check(guns.group_status(car,3)["overheated"],"sustained fire overheats")
	var shots:int=guns.shots
	guns.fire_assembly(car,[],[],aim,0.15,true,3)
	check(guns.shots==shots,"overheated blocked")
	guns.advance(4.0)
	check(not guns.group_status(car,3)["overheated"],"cooled")
	guns.fire_assembly(car,[],[],aim,0.15,true,3)
	check(guns.shots==shots+1,"resumes fire")
	check(model.parts[a]["weapon_config"]["group"]==2,"blueprint unchanged")
	print("Weapon group failures: ",failures)
	quit(0 if failures==0 else 1)
