extends RefCounted
const DURATION:=20.0
var active:=false
var complete:=false
var elapsed:=0.0
var frames:=0
var worst:=0.0
var over_33:=0
var over_50:=0
var samples:=0
var sample_elapsed:=0.0
var physics_sum:=0.0
var physics_peak:=0.0
var process_sum:=0.0
var draws_peak:=0
var objects_peak:=0
var memory_peak:=0
var context: Dictionary={}
var native_start:=PackedInt64Array()
var native_end:=PackedInt64Array()

func start(info: Dictionary,counters:PackedInt64Array=PackedInt64Array()) -> void:
	context=info.duplicate(true)
	native_start=counters.duplicate()
	native_end=counters.duplicate()
	active=true
	complete=false
	elapsed=0
	frames=0
	worst=0
	over_33=0
	over_50=0
	samples=0
	sample_elapsed=0
	physics_sum=0
	physics_peak=0
	process_sum=0
	draws_peak=0
	objects_peak=0
	memory_peak=0

func cancel() -> void:
	active=false
	complete=false

func observe(delta: float, metrics: Dictionary) -> void:
	if not active:
		return
	if not is_finite(delta) or delta<=0 or delta>0.5:
		cancel()
		return
	if native_start.size()==5:
		var current:PackedInt64Array=metrics.get("native_stats",PackedInt64Array())
		if current.size()!=5 or current[3]<native_end[3]:
			cancel()
			return
		native_end=current.duplicate()
	elapsed+=delta
	frames+=1
	worst=maxf(worst,delta*1000)
	over_33+=int(delta>1.0/30.0+0.001)
	over_50+=int(delta>0.05)
	sample_elapsed+=delta
	if sample_elapsed>=0.25 or samples==0:
		sample_elapsed=0
		samples+=1
		var physics: float=metrics["physics_ms"]
		physics_sum+=physics
		physics_peak=maxf(physics_peak,physics)
		process_sum+=float(metrics["process_ms"])
		draws_peak=maxi(draws_peak,int(metrics["draw_calls"]))
		objects_peak=maxi(objects_peak,int(metrics["objects"]))
		memory_peak=maxi(memory_peak,int(metrics["memory_bytes"]))
	if elapsed>=DURATION:
		active=false
		complete=true

func text() -> String:
	if not complete:
		return ""
	var lines: PackedStringArray=["Crafty Vehicles — device report","Version: "+str(context.get("version","unknown"))]
	for key in ["platform","renderer","backend","stock_3d","viewport","mode","parts","profile","target_fps","physics_hz","network"]:
		lines.append("%s: %s"%[key,str(context.get(key,"-"))])
	lines.append("Duration: %.2f s | frames: %d | mean FPS: %.2f"%[elapsed,frames,float(frames)/elapsed])
	lines.append("Worst frame: %.2f ms | >33 ms: %d | >50 ms: %d"%[worst,over_33,over_50])
	lines.append("Monitor samples: %d | physics mean/peak: %.3f / %.3f ms | process mean: %.3f ms"%[samples,physics_sum/maxi(1,samples),physics_peak,process_sum/maxi(1,samples)])
	lines.append("Peak draws: %d | objects: %d | engine static memory bytes: %d"%[draws_peak,objects_peak,memory_peak])
	if native_start.size()==5 and native_end.size()==5:
		var acquired:=native_end[3]-native_start[3]
		lines.append("Native selected frames: %d | selected FPS: %.2f | submitted: %d | dropped: %d | blocked: %d"%[acquired,float(acquired)/maxf(elapsed,0.001),native_end[0]-native_start[0],native_end[2]-native_start[2],native_end[4]-native_start[4]])
		lines.append("Selected GPU frames are not physical display refreshes. Godot FPS includes repeated native images.")
	lines.append("Frame delta and sampled Godot monitors; not GPU timings, total process RAM, thermal or battery readings.")
	return "\n".join(lines)
