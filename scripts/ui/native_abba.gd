extends RefCounted
# Four passes; compare effective native frame delivery, not UI loop FPS.
const ORDER:=["godot","native_gles3_experimental","native_gles3_experimental","godot"]
const WARMUP:=4.0
const DURATION:=20.0
const START_TIMEOUT:=12.0
const BINS:=501
var active:=false
var complete:=false
var reason:=""
var index:=0
var stage:="idle"
var elapsed:=0.0
var frames:=0
var histogram:=PackedInt32Array()
var start_counters:=PackedInt64Array()
var start_ticks:=0
var results:Array[Dictionary]=[]
var context:Dictionary={}

func start(info:Dictionary)->void:
	active=true
	complete=false
	reason=""
	index=0
	results.clear()
	context=info.duplicate(true)
	begin_pass()

func begin_pass()->void:
	stage="waiting"
	elapsed=0.0
	frames=0
	histogram.resize(BINS)
	histogram.fill(0)
	start_counters.clear()
	start_ticks=0

func expected()->String:
	return ORDER[index] if index<ORDER.size() else ""

func abort(why:String)->void:
	active=false
	complete=false
	stage="aborted"
	reason=why

func percentile(fraction:float)->int:
	var count:=0
	var goal:=maxi(1,ceili(frames*fraction))
	for i in range(BINS):
		count+=histogram[i]
		if count>=goal:
			return i
	return BINS-1

func camera_angle()->float:
	# Exactly one orbit per 4 seconds; warmup ends at same camera angle.
	return TAU*fmod(elapsed,WARMUP)/WARMUP if stage!="waiting" else 0.0

func observe(delta:float,backend:String,counters:PackedInt64Array,ticks:int)->String:
	if not active:
		return ""
	if not is_finite(delta) or delta<=0.0 or delta>0.5:
		abort("invalid frame delta / interruption")
		return "abort"
	var native:=expected()!="godot"
	if stage=="waiting":
		if backend!=expected() or (native and counters.size()!=5):
			elapsed+=delta
			if elapsed>=START_TIMEOUT:
				abort("backend startup timed out")
				return "abort"
			return ""
		stage="warmup"
		elapsed=0.0
		return ""
	if backend!=expected() or (native and counters.size()!=5):
		abort("renderer changed during pass")
		return "abort"
	elapsed+=delta
	if stage=="warmup":
		if elapsed>=WARMUP:
			stage="measure"
			elapsed=0.0
			start_counters=counters.duplicate()
			start_ticks=ticks
		return ""
	frames+=1
	histogram[clampi(ceili(delta*1000.0),0,BINS-1)]+=1
	if native:
		for i in range(5):
			if counters[i]<start_counters[i]:
				abort("native counters reset")
				return "abort"
	if elapsed<DURATION:
		return ""
	var effective:=float(counters[3]-start_counters[3]) if native else float(frames)
	results.append({"pass":index+1,"backend":expected(),"seconds":elapsed,"host_frames":frames,"host_fps":float(frames)/elapsed,"effective_frames":int(effective),"effective_fps":effective/elapsed,"p95_host_ms_upper":percentile(0.95),"p99_host_ms_upper":percentile(0.99),"physics_hz":float(ticks-start_ticks)/elapsed,"native_submitted":counters[0]-start_counters[0] if native else 0,"native_dropped":counters[2]-start_counters[2] if native else 0,"native_blocked":counters[4]-start_counters[4] if native else 0})
	index+=1
	if index==ORDER.size():
		active=false
		complete=true
		stage="complete"
		return "done"
	begin_pass()
	return "next"

func summary()->Dictionary:
	if not complete or results.size()!=4:
		return {}
	var stock_frames:=int(results[0]["effective_frames"])+int(results[3]["effective_frames"])
	var native_frames:=int(results[1]["effective_frames"])+int(results[2]["effective_frames"])
	var stock_fps:=float(stock_frames)/(float(results[0]["seconds"])+float(results[3]["seconds"]))
	var native_fps:=float(native_frames)/(float(results[1]["seconds"])+float(results[2]["seconds"]))
	return {"stock_fps":stock_fps,"native_selected_fps":native_fps,"relative_percent":100.0*(native_fps/maxf(stock_fps,0.001)-1.0),"passes":results.duplicate(true),"context":context.duplicate(true),"note":"Stationary intact starter, identical camera orbit; selected frames are not display refreshes. Visual parity is not established."}

func text()->String:
	if complete:
		return JSON.stringify(summary(),"  ")
	return "ABBA interrupted: "+reason if stage=="aborted" else "No completed ABBA measurement."
