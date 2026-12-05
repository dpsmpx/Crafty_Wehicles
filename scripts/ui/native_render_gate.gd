extends RefCounted
# Own only the viewport flag we changed. Never disable 3D while initializing.
const STALL_MS:=2000
var viewport:Viewport
var last_serial:=0
var last_progress_ms:=0

func active()->bool:
	return is_instance_valid(viewport)

func activate(target:Viewport,texture_valid:bool,serial:int,now_ms:int)->bool:
	if active() or not is_instance_valid(target) or target.disable_3d or not texture_valid or serial<=0:
		return false
	viewport=target
	last_serial=serial
	last_progress_ms=now_ms
	target.disable_3d=true
	return true

func observe(serial:int,now_ms:int)->bool:
	if not active() or not viewport.disable_3d or serial<last_serial:
		return false
	if serial>last_serial:
		last_serial=serial
		last_progress_ms=now_ms
	return now_ms-last_progress_ms<STALL_MS

func release()->void:
	if active():
		viewport.disable_3d=false
	viewport=null
	last_serial=0
	last_progress_ms=0
