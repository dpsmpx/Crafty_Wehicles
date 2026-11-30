extends RefCounted
# Original procedural sound assets, generated once per session. No streaming
# synthesis, external assets, downloads, or per-frame PCM allocation.
const RATE := 22050
const LOOP_LENGTH := 0.25
static var cache: Dictionary = {}

static func get_sound(kind: String) -> AudioStreamWAV:
	if cache.has(kind):
		return cache[kind]
	var loop := kind in ["engine","electric","road","gravel","mud","ice","actuator"]
	var duration := LOOP_LENGTH if loop else float({"shot":0.19,"impact":0.23,"break":0.30,"attach":0.14,"release":0.12,"reload":0.17,"checkpoint":0.20,"finish":0.48,"fail":0.40}.get(kind,0.12))
	var count := roundi(RATE*duration)
	var bytes := PackedByteArray()
	bytes.resize(count*2)
	var rng := RandomNumberGenerator.new()
	rng.seed = 27183 + kind.hash()
	var low := 0.0
	for i in range(count):
		var t := float(i)/RATE
		var phase := float(i)/count
		var noise := rng.randf_range(-1.0,1.0)
		low = lerpf(low,noise,0.15)
		var value := 0.0
		match kind:
			"engine":
				value = 0.38*sin(TAU*80*t)+0.20*sin(TAU*160*t)+0.11*sin(TAU*240*t)+0.12*low
			"electric":
				value = 0.40*sin(TAU*240*t)+0.14*sin(TAU*480*t)+0.06*low
			"road","gravel","mud","ice":
				var roughness: float = {"road":0.28,"gravel":0.75,"mud":0.40,"ice":0.18}[kind]
				value = roughness*(0.65*low+0.20*noise)+0.08*sin(TAU*48*t)
			"actuator":
				value = 0.35*sin(TAU*160*t)+0.15*sin(TAU*320*t)+0.05*noise
			"shot":
				value = (0.48*sin(TAU*(420*t-650*t*t))+0.28*noise)*exp(-18*t)
			"impact","break":
				value = (0.65*low+0.35*noise+0.22*sin(TAU*95*t))*exp(-13*t)
			"attach","release","reload":
				value = (0.40*sin(TAU*360*t)+0.25*noise)*exp(-28*t)
			"checkpoint","finish":
				value = 0.38*sin(TAU*(520 if phase<0.5 else 780)*t)*sin(PI*phase)
			"fail":
				value = 0.36*sin(TAU*(300*t-170*t*t))*sin(PI*phase)
			_:
				value = 0.20*sin(TAU*440*t)*sin(PI*phase)
		# Fade transients and seam noise, avoiding hard discontinuities.
		var edge := minf(1.0,minf(phase,1.0-phase)*40.0)
		bytes.encode_s16(i*2,roundi(clampf(value*edge,-0.95,0.95)*32767))
	var stream := AudioStreamWAV.new()
	stream.format = AudioStreamWAV.FORMAT_16_BITS
	stream.mix_rate = RATE
	stream.stereo = false
	stream.data = bytes
	if loop:
		stream.loop_mode = AudioStreamWAV.LOOP_FORWARD
		stream.loop_begin = 0
		stream.loop_end = count
	cache[kind] = stream
	return stream
