extends Texture2D
# A borrowed RenderingServer wrapper. The bridge owns the GL texture and RID.
# This resource must be detached from all CanvasItems before release.
var borrowed_rid:=RID()
var dimensions:=Vector2i.ZERO

func _get_rid()->RID:
	return borrowed_rid
func _get_width()->int:
	return dimensions.x
func _get_height()->int:
	return dimensions.y
func _has_alpha()->bool:
	return false
func _is_pixel_opaque(_x:int,_y:int)->bool:
	return true
