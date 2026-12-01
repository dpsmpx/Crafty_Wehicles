extends RefCounted
const Catalog = preload("res://scripts/domain/catalog.gd")
const SignalOps=preload("res://scripts/domain/signal_ops.gd")
const Config = preload("res://scripts/domain/logic_config.gd")

# A channel is the bus, not a direct wire. Every producer and subscriber
# appears exactly once in the corresponding column for each used port.
static func build(model) -> Array[Dictionary]:
	var rows: Array[Dictionary] = []
	for channel in range(1, Config.CHANNELS + 1):
		rows.append({"channel": channel, "sources": [], "sinks": []})
	for cell in model.parts:
		var part: Dictionary = model.parts[cell]
		var config: Dictionary = part.get("logic", {})
		if config.is_empty():
			continue
		var kind: String = part["kind"]
		var op: String = Catalog.TYPES[kind].get("logic", "")
		if not op.is_empty() and config["out"] > 0:
			rows[config["out"] - 1]["sources"].append({"cell": cell, "kind": kind, "port": "OUT", "id": part["id"]})
		var ports: Array[String] = []
		if op in SignalOps.BINARY:
			ports = ["a","b"]
		elif op in SignalOps.UNARY or Catalog.TYPES[kind].has("actuator") or kind in ["lamp","switch","gripper"]:
			ports = ["a"]
		elif kind in ["cab","winch"]:
			ports = ["a","b"]
		for port in ports:
			var channel: int = config[port]
			if channel > 0:
				rows[channel-1]["sinks"].append({"cell":cell,"kind":kind,"port":port.to_upper(),"id":part["id"]})
	return rows
