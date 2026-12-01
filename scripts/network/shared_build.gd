extends RefCounted

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Commands = preload("res://scripts/domain/build_commands.gd")
const Catalog = preload("res://scripts/domain/catalog.gd")
const LogicConfig = preload("res://scripts/domain/logic_config.gd")
const Protocol = preload("res://scripts/network/protocol.gd")
const HISTORY_LIMIT := 32
const MAX_OPERATION_BYTES := 1024
var model = Blueprint.new()
var revision := 0
var undo_stack: Array[Dictionary] = []
var redo_stack: Array[Dictionary] = []

func setup(payload: Dictionary) -> bool:
	if not model.decode(payload):
		return false
	revision = 1
	undo_stack.clear()
	redo_stack.clear()
	return true

func apply(expected: int, payload: String, host: bool) -> bool:
	if expected!=revision or revision>=Protocol.MAX_REVISION or payload.length()>MAX_OPERATION_BYTES or payload.to_utf8_buffer().size()>MAX_OPERATION_BYTES:
		return false
	var op: Variant = JSON.parse_string(payload)
	if not op is Dictionary or not op.get("type") is String:
		return false
	var type: String = op["type"]
	var before: Dictionary = model.encode()
	if type in ["undo","redo"]:
		if not host:
			return false
		var source := undo_stack if type=="undo" else redo_stack
		var destination := redo_stack if type=="undo" else undo_stack
		if source.is_empty():
			return false
		var restore: Dictionary = source.back().duplicate(true)
		# Never recycle an already allocated part ID during this session.
		restore["next_id"] = maxi(int(restore["next_id"]),model.next_id)
		if not model.decode(restore):
			return false
		source.pop_back()
		destination.append(before)
		revision += 1
		return true
	var cell_data: Variant = op.get("cell")
	if not cell_data is Array or cell_data.size()!=3:
		return false
	if not Blueprint.integer_in(cell_data[0],-16,16) or not Blueprint.integer_in(cell_data[1],0,16) or not Blueprint.integer_in(cell_data[2],-16,16):
		return false
	var cell := Vector3i(int(cell_data[0]),int(cell_data[1]),int(cell_data[2]))
	var mirror: Variant = op.get("mirror",false)
	if not mirror is bool:
		return false
	var success := false
	match type:
		"place":
			var kind: Variant = op.get("kind")
			var yaw: Variant = op.get("yaw")
			if not kind is String or not Catalog.TYPES.has(kind) or not Blueprint.integer_in(yaw,0,23):
				return false
			success = Commands.place(model,cell,kind,int(yaw),mirror)
		"remove","rotate","logic","paint","weapon_config","wheel_config","transmission","actuator_config":
			if not model.has_cell(cell):
				return false
			var anchor: Vector3i = model.anchor_at(cell)
			if not Blueprint.integer_in(op.get("part"),1,100000000) or int(op["part"])!=int(model.parts[anchor]["id"]):
				return false
			if type=="remove":
				success = Commands.remove(model,cell,mirror)
			elif type=="rotate":
				if not Blueprint.integer_in(op.get("axis"),0,2):
					return false
				success = Commands.rotate(model,cell,mirror,[Vector3.RIGHT,Vector3.UP,Vector3.BACK][int(op["axis"])])
			elif type=="actuator_config":
				var config:=Blueprint.ActuatorConfig.normalize(model.parts[anchor]["kind"],op.get("config"))
				if not config.is_empty():
					success=model.configure_actuator(anchor,config) and model.encode()!=before
			elif type=="transmission":
				var config:=Blueprint.TransmissionConfig.normalize(op.get("config"))
				if not config.is_empty():
					success=model.configure_transmission(anchor,config) and model.encode()!=before
			elif type=="wheel_config":
				var config:=Blueprint.WheelConfig.normalize(op.get("config"))
				if not config.is_empty():
					success=Commands.tune_wheel(model,anchor,config,mirror)
			elif type=="weapon_config":
				var config:=Blueprint.WeaponConfig.normalize(op.get("config"))
				if not config.is_empty():
					success=model.configure_weapon(anchor,config) and model.encode()!=before
			elif type=="paint":
				if not Blueprint.Paint.valid(op.get("paint")):
					return false
				success=Commands.paint(model,cell,int(op["paint"]),mirror)
			else:
				var config := LogicConfig.normalize(op.get("config"))
				if not config.is_empty():
					success = model.configure_logic(anchor,config)
	if not success:
		return false
	undo_stack.append(before)
	if undo_stack.size()>HISTORY_LIMIT:
		undo_stack.pop_front()
	redo_stack.clear()
	revision += 1
	return true
