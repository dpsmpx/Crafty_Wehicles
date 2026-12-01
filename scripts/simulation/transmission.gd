extends RefCounted
const Config=preload("res://scripts/domain/transmission_config.gd")
const SHIFT_SECONDS:=0.25
const DIRECT:=5
var config: Dictionary=Config.DEFAULT.duplicate()
var gear:=1
var displayed_gear:=DIRECT
var shift_left:=0.0
var multiplier:=1.0
var direction_blocked:=false

func setup(value: Dictionary) -> void:
	var normalized:=Config.normalize(value)
	config=Config.DEFAULT.duplicate() if normalized.is_empty() else normalized
	gear=1
	displayed_gear=DIRECT if config["mode"]=="direct" else 1
	shift_left=0
	multiplier=1
	direction_blocked=false

func shift(direction: int) -> bool:
	if config["mode"]!="manual" or shift_left>0 or direction not in [-1,1]:
		return false
	var target:=clampi(gear+direction,0,4)
	if target==gear:
		return false
	gear=target
	displayed_gear=gear
	shift_left=SHIFT_SECONDS
	return true

# Returns normalized effective accelerator demand. The multiplier is applied
# separately to available motor force, preserving the existing electrical model.
func step(throttle: float,signed_speed: float,delta: float,braking: bool) -> float:
	multiplier=1.0
	direction_blocked=false
	throttle=clampf(throttle,-1,1)
	if config["mode"]=="direct":
		displayed_gear=DIRECT
		return throttle
	shift_left=maxf(0.0,shift_left-maxf(delta,0.0))
	var band: Dictionary=Config.BANDS[config["profile"]]
	var speed:=absf(signed_speed)
	if config["mode"]=="auto" and shift_left<=0:
		var old:=gear
		if throttle<0:
			gear=1
		elif gear<4 and signed_speed>=float(band["speed"][gear-1])*0.86 and throttle>0.05 and not braking:
			gear+=1
		elif gear>1 and signed_speed<float(band["speed"][gear-2])*0.64:
			gear-=1
		if old!=gear:
			shift_left=SHIFT_SECONDS
	displayed_gear=gear
	if gear==0:
		multiplier=0
		return 0
	if throttle<0 and signed_speed<=2.0:
		displayed_gear=-1
	if braking:
		return 0
	if (throttle<0 and signed_speed>2.0) or (throttle>0 and signed_speed< -2.0):
		direction_blocked=true
		multiplier=0
		return 0
	if shift_left>0:
		multiplier=0
		return 0
	var limit:=6.0 if throttle<0 else float(band["speed"][gear-1])
	multiplier=1.0 if throttle<0 else float(band["force"][gear-1])
	return throttle*clampf((limit-speed)/(limit*0.18),0,1)
