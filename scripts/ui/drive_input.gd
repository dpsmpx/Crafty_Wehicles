extends RefCounted

# A single input mixer for offline and authoritative network driving.
# Digital controls win per axis, even when both opposite directions are held.
var awaiting_release := false

static func neutral(brake: bool = true) -> Dictionary:
	return {"throttle":0.0,"steer":0.0,"brake":brake,"fire":false,"pressed":false}

static func finite_axis(value: float, lower: float, upper: float) -> float:
	return clampf(value,lower,upper) if is_finite(value) else 0.0

static func axis(value: float, dead_zone: float) -> float:
	var v:=finite_axis(value,-1.0,1.0)
	var dead:=clampf(dead_zone,0.05,0.40) if is_finite(dead_zone) else 0.16
	if absf(v)<=dead:
		return 0.0
	return signf(v)*(absf(v)-dead)/(1.0-dead)

static func mix(digital: Dictionary, pad: Dictionary, dead_zone: float, trigger_dead_zone: float, invert: bool) -> Dictionary:
	var gas: bool=digital.get("gas",false)
	var reverse: bool=digital.get("reverse",false)
	var left: bool=digital.get("left",false)
	var right: bool=digital.get("right",false)
	var digital_brake: bool=digital.get("brake",false)
	var digital_fire: bool=digital.get("fire",false)
	var pad_steer:=axis(float(pad.get("steer",0.0)),dead_zone)* (1.0 if invert else -1.0)
	var forward:=axis(finite_axis(float(pad.get("gas",0.0)),0,1),trigger_dead_zone)
	var backward:=axis(finite_axis(float(pad.get("reverse",0.0)),0,1),trigger_dead_zone)
	var pad_brake: bool=pad.get("brake",false)
	var pad_fire: bool=pad.get("fire",false)
	var throttle:=float(gas)-float(reverse) if gas or reverse else forward-backward
	var steering:=float(left)-float(right) if left or right else pad_steer
	var braking:=digital_brake or pad_brake
	var firing:=digital_fire or pad_fire
	return {"throttle":0.0 if braking else throttle,"steer":steering,"brake":braking,"fire":firing,
		"pressed":gas or reverse or left or right or braking or firing or pad_steer!=0.0 or forward!=0.0 or backward!=0.0}

func require_release() -> void:
	awaiting_release=true

func gate(command: Dictionary, permitted: bool) -> Dictionary:
	if not permitted:
		require_release()
		return neutral()
	if awaiting_release:
		if not command["pressed"]:
			awaiting_release=false
		# Do not replay a held input across a lifecycle or controller change.
		return neutral()
	return command
