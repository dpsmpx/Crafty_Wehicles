extends RefCounted
const NAMES:=["Factory color","Red paint","Blue paint","Green paint","Yellow paint","Orange paint","White paint","Graphite paint","Violet paint"]
const COLORS: Array[Color]=[Color.WHITE,Color(0.78,0.20,0.18),Color(0.18,0.42,0.82),Color(0.23,0.64,0.34),Color(0.86,0.72,0.18),Color(0.88,0.43,0.17),Color(0.84,0.85,0.84),Color(0.24,0.26,0.30),Color(0.55,0.33,0.72)]
static func valid(value: Variant) -> bool:
	return (value is int or value is float) and is_finite(float(value)) and float(value)==floorf(float(value)) and value>=0 and value<NAMES.size()
static func body_color(factory: Color,index: int) -> Color:
	return COLORS[index] if index>0 and index<COLORS.size() else factory
