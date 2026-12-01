extends SceneTree
const Blueprint=preload("res://scripts/domain/blueprint.gd")
const Config=preload("res://scripts/domain/actuator_config.gd")
const Orientation=preload("res://scripts/domain/orientation.gd")
const Assembly=preload("res://scripts/simulation/assembly.gd")
const Group=preload("res://scripts/domain/group_clipboard.gd")
const Shared=preload("res://scripts/network/shared_build.gd")
const Board=preload("res://scripts/domain/logic_board.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")
var failures:=0
func check(ok:bool,message:String)->void:
	if not ok:
		push_error(message)
		failures+=1
func _initialize()->void:
	call_deferred("run_test")
func run_test()->void:
	check(Catalog.TYPES.size()==68,"68 components")
	check(Config.normalize("block",{}).is_empty() and Config.normalize("servo",{"range":101}).is_empty() and Config.normalize("piston",{"bipolar":true}).is_empty(),"invalid settings")
	for kind in ["servo_heavy","piston_long"]:
		var model=Blueprint.new()
		model.starter()
		var base:=Vector3i(0,1,1)
		var angular: bool=kind=="servo_heavy"
		check(model.add(base,kind,Orientation.turn(0,Vector3.RIGHT,-1)),"base")
		model.add(Vector3i(0,2,1),"actuator_head",Orientation.turn(0,Vector3.RIGHT,1))
		model.add(Vector3i(0,3,1),"block")
		model.add(Vector3i(-1,1,1),"battery_large")
		var config: Dictionary={"range":50,"speed":80,"force":120,"initial":50,"bipolar":angular}
		check(model.configure_actuator(base,config),"configuration")
		var original: Dictionary=model.encode()
		var copy=Blueprint.new()
		check(copy.decode(JSON.parse_string(JSON.stringify(original))) and copy.encode()==original,"roundtrip")
		var bad: Dictionary=original.duplicate(true)
		for row in bad["parts"]:
			if row.has("actuator_config"):
				row["actuator_config"]["force"]=999
		check(not copy.decode(bad) and copy.encode()==original,"atomic invalid decode")
		var group=Group.new()
		check(group.copy_box(model,base,base)==1 and group.paste(copy,Vector3i(4,1,1)),"copy")
		check(copy.parts[Vector3i(4,1,1)]["actuator_config"]==config,"copied config")
		var shared=Shared.new()
		check(shared.setup(original),"shared setup")
		check(shared.apply(1,JSON.stringify({"type":"actuator_config","cell":[0,1,1],"part":model.parts[base]["id"],"config":{"range":75}}),false),"shared tune")
		check(model.configure_logic(base,{"a":2}),"variant logic support")
		check(Board.build(model)[1]["sinks"].size()==1,"variant board port")
		var car:=Assembly.new()
		root.add_child(car)
		if not car.setup(model,Vector3(0,5,0)):
			quit(1)
			return
		car.driver.freeze=true
		car.automation.enabled=false
		var link: Dictionary=car.actuators()[0]
		var limit:=PI/4.0 if angular else 0.75
		check(is_equal_approx(float(link["target"]),limit*0.5),"initial target")
		check(is_equal_approx(float(link["profile"]["limit"]),limit),"travel limit")
		var moving:VehicleBody3D=link["b"]
		moving.gravity_scale=0.0
		if angular:
			var hinge:HingeJoint3D=link["joint"]
			check(is_equal_approx(hinge.get_param(HingeJoint3D.PARAM_LIMIT_UPPER),limit),"hinge physical limit")
			check(is_equal_approx(Config.signal_target(link["profile"],0),-limit) and is_zero_approx(Config.signal_target(link["profile"],0.5)),"bidirectional signal")
		else:
			var slider:SliderJoint3D=link["joint"]
			check(is_equal_approx(slider.get_param(SliderJoint3D.PARAM_LINEAR_LIMIT_UPPER),0.8),"slider physical limit")
		for i in range(10):
			car.adjust_actuator(1)
		check(is_equal_approx(float(link["target"]),limit),"manual limit")
		var charge:float=car.energy.storage_ratio()
		for i in range(120):
			car.step_energy(0,1.0/60)
			await physics_frame
		check(absf(float(link["position"]))>0.03 and car.energy.storage_ratio()<charge,"powered movement "+kind)
		car.hit_part(car.driver,link["part_a"],10000)
		check(link["broken"],"destroyed variant releases joint")
		car.queue_free()
		await process_frame
	print("Actuator configuration failures: ",failures)
	quit(0 if failures==0 else 1)
