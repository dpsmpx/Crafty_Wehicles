extends RefCounted

# Quality changes are visual only: physics tick rate, inputs, collisions and
# network rate are never altered by this controller.
const PROFILES := ["low","balanced","high","auto"]
const SCALES := [0.60,0.80,1.0]
const WINDOW := 2.0
const DOWN_WINDOWS := 2
const UP_WINDOWS := 5
var profile := "high"
var tier := 2
var target := 120
var shadows := true
var elapsed := 0.0
var frame_count := 0
var low_windows := 0
var high_windows := 0
var cooldown := 0.0
var measured_fps := 0.0
var worst_frame_ms := 0.0
var window_worst := 0.0

func configure(mode: String, fps: int, want_shadows: bool) -> void:
	profile=mode if mode in PROFILES else "high"
	target=fps if fps in [30,60,90,120] else 120
	shadows=want_shadows
	tier=1 if profile=="auto" else PROFILES.find(profile)
	reset_samples()

func reset_samples() -> void:
	elapsed=0.0
	frame_count=0
	low_windows=0
	high_windows=0
	cooldown=0.0
	measured_fps=0.0
	worst_frame_ms=0.0
	window_worst=0.0

func observe(delta: float) -> bool:
	# Ignore app suspension and invalid samples; do not treat them as load.
	if not is_finite(delta) or delta<=0 or delta>0.5:
		reset_samples()
		return false
	elapsed+=delta
	frame_count+=1
	window_worst=maxf(window_worst,delta*1000.0)
	cooldown=maxf(0,cooldown-delta)
	if elapsed<WINDOW:
		return false
	measured_fps=float(frame_count)/elapsed
	worst_frame_ms=window_worst
	elapsed=0
	frame_count=0
	window_worst=0
	if profile!="auto" or cooldown>0:
		low_windows=0
		high_windows=0
		return false
	if measured_fps<float(target)*0.82:
		low_windows+=1
		high_windows=0
	elif measured_fps>=float(target)*0.96:
		high_windows+=1
		low_windows=0
	else:
		low_windows=0
		high_windows=0
	var old:=tier
	if low_windows>=DOWN_WINDOWS and tier>0:
		tier-=1
	elif high_windows>=UP_WINDOWS and tier<2:
		tier+=1
	if old!=tier:
		cooldown=6.0
		low_windows=0
		high_windows=0
		return true
	return false

func apply(viewport: Viewport, light: DirectionalLight3D) -> void:
	# Bilinear 3D scaling also works without advanced temporal upscalers.
	viewport.scaling_3d_mode=Viewport.SCALING_3D_MODE_BILINEAR
	viewport.scaling_3d_scale=SCALES[tier]
	viewport.msaa_3d=Viewport.MSAA_2X if tier==2 else Viewport.MSAA_DISABLED
	light.shadow_enabled=shadows and tier>0
	# Retain the engine's original full shadow distance; no geometry or shadow reduction.
	light.directional_shadow_max_distance=100.0

func tier_name() -> String:
	return PROFILES[tier]

func report() -> Dictionary:
	return {
		"fps":measured_fps,
		"worst_frame_ms":worst_frame_ms,
		"process_ms":Performance.get_monitor(Performance.TIME_PROCESS)*1000.0,
		"physics_ms":Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS)*1000.0,
		"draw_calls":int(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)),
		"objects":int(Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME)),
		"active_bodies":int(Performance.get_monitor(Performance.PHYSICS_3D_ACTIVE_OBJECTS)),
		"tier":tier_name(),"scale":SCALES[tier]
	}
