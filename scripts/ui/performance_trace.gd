extends RefCounted

# Constant work per frame; one structured sample per two seconds. The built-in
# engine log also includes stdout, warnings and errors, including before UI init.
const WINDOW:=2.0
const BINS:=256
const LOG_PATH:="user://logs/godot.log"
var histogram:=PackedInt32Array()
var frames:=0
var elapsed:=0.0
var worst:=0.0
var missed_120:=0
var physics_ticks:=0
var script_us:=0
var script_peak_us:=0

func _init() -> void:
	histogram.resize(BINS)

func reset_window() -> void:
	histogram.fill(0)
	frames=0
	elapsed=0.0
	worst=0.0
	missed_120=0
	physics_ticks=0
	script_us=0
	script_peak_us=0

func physics_tick(usec: int) -> void:
	physics_ticks+=1
	script_us+=maxi(0,usec)
	script_peak_us=maxi(script_peak_us,usec)

func observe(delta: float) -> bool:
	if not is_finite(delta) or delta<=0.0 or delta>0.5:
		reset_window()
		return false
	frames+=1
	elapsed+=delta
	var ms:=delta*1000.0
	worst=maxf(worst,ms)
	missed_120+=int(ms>1000.0/120.0+0.25)
	histogram[clampi(ceili(ms),0,BINS-1)]+=1
	return elapsed>=WINDOW

func percentile(fraction: float) -> int:
	var threshold:=maxi(1,ceili(frames*fraction))
	var sum:=0
	for i in range(BINS):
		sum+=histogram[i]
		if sum>=threshold:
			return i
	return 0

func snapshot() -> Dictionary:
	return {"frames":frames,"seconds":elapsed,"fps":float(frames)/maxf(elapsed,0.000001),"p50_ms_upper":percentile(0.5),"p95_ms_upper":percentile(0.95),"p99_ms_upper":percentile(0.99),"worst_ms":worst,"missed_120":missed_120,"physics_ticks":physics_ticks,"observed_physics_hz":float(physics_ticks)/maxf(elapsed,0.000001),"script_cpu_ms_per_second":float(script_us)/1000.0/maxf(elapsed,0.000001),"script_tick_mean_us":float(script_us)/maxi(1,physics_ticks),"script_tick_peak_us":script_peak_us}

func event(name: String, data: Dictionary) -> void:
	print("[CV] ",Time.get_datetime_string_from_system(true),"Z ",name," ",JSON.stringify(data))

func sample(context: Dictionary, viewport: Viewport, metrics: Dictionary) -> void:
	var data:=snapshot()
	data.merge(context)
	data.merge({"physics_monitor_ms":metrics["physics_ms"],"process_monitor_ms":metrics["process_ms"],"draws":metrics["draw_calls"],"objects":metrics["objects"],"active_bodies":metrics["active_bodies"],"tier":metrics["tier"],"scale":metrics["scale"],"static_memory_bytes":int(Performance.get_monitor(Performance.MEMORY_STATIC))})
	if DisplayServer.get_name()!="headless":
		var rid:=viewport.get_viewport_rid()
		for pass_info in [["visible",Viewport.RENDER_INFO_TYPE_VISIBLE],["shadow",Viewport.RENDER_INFO_TYPE_SHADOW],["canvas",Viewport.RENDER_INFO_TYPE_CANVAS]]:
			var prefix: String=pass_info[0]
			data[prefix+"_draws"]=viewport.get_render_info(pass_info[1],Viewport.RENDER_INFO_DRAW_CALLS_IN_FRAME)
			data[prefix+"_objects"]=viewport.get_render_info(pass_info[1],Viewport.RENDER_INFO_OBJECTS_IN_FRAME)
			data[prefix+"_primitives"]=viewport.get_render_info(pass_info[1],Viewport.RENDER_INFO_PRIMITIVES_IN_FRAME)
		var gpu:=RenderingServer.viewport_get_measured_render_time_gpu(rid)
		var cpu:=RenderingServer.viewport_get_measured_render_time_cpu(rid)
		data["gpu_render_ms"]=gpu if gpu>0.0 else null
		data["cpu_render_ms"]=cpu if cpu>0.0 else null
		data["render_setup_ms"]=RenderingServer.get_frame_setup_time_cpu()
	event("performance",data)
	reset_window()

static func read_full_log(path: String=LOG_PATH) -> String:
	# No app-side clipping or filtering; include warnings and engine output.
	if not FileAccess.file_exists(path):
		return ""
	return FileAccess.get_file_as_string(path)
