extends RefCounted
const RATE := 15.0
const CAPACITY := 8
const DELAY := 2.0
const MAX_EXTRAPOLATION := 1.5
var frames: Array[Dictionary] = []
var cursor := -1.0
var received := 0
var missing := 0
var newest := -1
var arrival := -1
var jitter := 0.0

func push(tick: int, states: Dictionary, now: int) -> bool:
	if tick<=newest:
		return false
	if newest>=0:
		var gap := tick-newest
		missing += gap-1
		var difference := absf(float(now-arrival)-gap*1000.0/RATE)
		jitter = lerpf(jitter,difference,0.125)
	received += 1
	newest = tick
	arrival = now
	frames.append({"tick":tick,"states":states})
	while frames.size()>CAPACITY:
		frames.pop_front()
	if cursor<0 or cursor<float(frames[0]["tick"]):
		cursor = maxf(float(frames[0]["tick"]),float(tick)-DELAY)
	return true

func loss_percent() -> float:
	return 100.0*missing/maxf(1.0,received+missing)

func advance(delta: float) -> Dictionary:
	if frames.is_empty():
		return {}
	var desired := float(newest)-DELAY
	var rate := RATE*clampf(1.0+(desired-cursor)*0.15,0.8,1.2)
	cursor = minf(cursor+delta*rate,float(newest)+MAX_EXTRAPOLATION)
	var left: Dictionary = frames[0]
	var right: Dictionary = frames[-1]
	for i in range(1,frames.size()):
		if float(frames[i]["tick"])>=cursor:
			right = frames[i]
			left = frames[i-1]
			break
		left = frames[i]
	var span := float(right["tick"])-float(left["tick"])
	var alpha := clampf((cursor-float(left["tick"]))/maxf(1.0,span),0,1)
	var extrapolation := clampf((cursor-float(newest))/RATE,0,MAX_EXTRAPOLATION/RATE)
	return {"a":left["states"],"b":right["states"],"alpha":alpha,"extra":extrapolation}

func remove(id: int) -> void:
	for frame in frames:
		frame["states"].erase(id)
