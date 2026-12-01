extends RefCounted
# Normalized signals. Stateful operators return the next state explicitly.
const BINARY:=["and","or","xor","nand","nor","add","subtract","multiply","min","max","latch"]
const UNARY:=["not","compare","timer","edge"]
static func evaluate(op: String,a: float,b: float,threshold: float,previous: float) -> Vector2:
	a=clampf(a,0.0,1.0)
	b=clampf(b,0.0,1.0)
	var value:=0.0
	var state:=previous
	match op:
		"and": value=float(a>=0.5 and b>=0.5)
		"or": value=float(a>=0.5 or b>=0.5)
		"not": value=float(a<0.5)
		"xor": value=float((a>=0.5)!=(b>=0.5))
		"nand": value=float(not (a>=0.5 and b>=0.5))
		"nor": value=float(not (a>=0.5 or b>=0.5))
		"compare": value=float(a>=threshold)
		"add": value=minf(1.0,a+b)
		"subtract": value=maxf(0.0,a-b)
		"multiply": value=a*b
		"min": value=minf(a,b)
		"max": value=maxf(a,b)
		"constant": value=clampf(threshold,0.0,1.0)
		"latch":
			state=0.0 if b>=0.5 else (1.0 if a>=0.5 else previous)
			value=state
		"edge":
			value=float(a>=0.5 and previous<0.5)
			state=float(a>=0.5)
	return Vector2(value,state)
