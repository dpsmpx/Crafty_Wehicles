extends RefCounted

const PRESETS := ["center","split","mirrored"]
const GAP := 6.0

# Rectangles are in logical viewport units, not physical display pixels.
static func rectangles(width: float, ids: Array, preset: String, scale: float, margin: float) -> Dictionary:
	var result: Dictionary={}
	if ids.is_empty() or width<=0:
		return result
	var edge:=minf(clampf(margin,8,48),width*0.08)
	var usable:=maxf(1.0,width-edge*2)
	var count:=ids.size()
	var gap:=minf(GAP,usable/(count*4.0))
	var w:=minf(132.0*clampf(scale,0.8,1.2),(usable-gap*(count-1))/count)
	var h:=80.0*clampf(scale,0.8,1.2)
	var total:=count*w+(count-1)*gap
	var order:=ids.duplicate()
	if preset=="mirrored":
		order.reverse()
	var start:=edge+(usable-total)*0.5
	for i in range(count):
		var x:=start+i*(w+gap)
		if preset in ["split","mirrored"]:
			var first_count:=count-2 if preset=="mirrored" else 2
			x=edge+i*(w+gap) if i<first_count else width-edge-(count-i)*w-(count-i-1)*gap
		result[order[i]]=Rect2(x,0,w,h)
	return result
