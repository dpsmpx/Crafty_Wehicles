extends Node

const Protocol = preload("res://scripts/network/protocol.gd")
signal changed
var api: SceneMultiplayer
var transport: ENetMultiplayerPeer
var state := "Offline"
var players: Dictionary = {}
var pending: Dictionary = {}
var last_publish: Dictionary = {}
var local_name := "Player"
var connected_at := 0
var room_revision := 0
var received_revision := -1
var error_text := ""
const HANDSHAKE_MS := 7000
const PUBLISH_MS := 500

func _ready() -> void:
	api = SceneMultiplayer.new()
	api.allow_object_decoding = false
	get_tree().set_multiplayer(api,get_path())
	api.peer_connected.connect(peer_joined)
	api.peer_disconnected.connect(peer_left)
	api.connected_to_server.connect(connected)
	api.connection_failed.connect(connection_failed)
	api.server_disconnected.connect(server_lost)

func host(port: int, display_name: String) -> bool:
	if not Protocol.valid_port(port):
		return reject("Invalid port.")
	close_room()
	var peer := ENetMultiplayerPeer.new()
	var result := peer.create_server(port,Protocol.MAX_PLAYERS-1)
	if result != OK:
		return reject("Could not start host.")
	local_name = Protocol.clean_name(display_name)
	transport = peer
	api.multiplayer_peer = peer
	state = "Hosting"
	players[1] = {"name":local_name,"revision":0,"design":{}}
	room_revision = 1
	changed.emit()
	return true

func join(address: String, port: int, display_name: String) -> bool:
	if not Protocol.valid_address(address) or not Protocol.valid_port(port):
		return reject("Invalid IP or port.")
	close_room()
	var peer := ENetMultiplayerPeer.new()
	var result := peer.create_client(address,port)
	if result != OK:
		return reject("Could not connect.")
	local_name = Protocol.clean_name(display_name)
	transport = peer
	api.multiplayer_peer = peer
	state = "Connecting"
	connected_at = Time.get_ticks_msec()
	changed.emit()
	return true

func reject(message: String) -> bool:
	error_text = message
	changed.emit()
	return false

func close_room() -> void:
	state = "Offline"
	if is_instance_valid(transport):
		transport.close()
	if is_instance_valid(api):
		api.multiplayer_peer = null
	transport = null
	players.clear()
	pending.clear()
	last_publish.clear()
	room_revision = 0
	received_revision = -1
	error_text = ""
	changed.emit()

func local_id() -> int:
	return api.get_unique_id() if state in ["Hosting","Joined"] else 0

func peer_joined(id: int) -> void:
	if state == "Hosting":
		pending[id] = Time.get_ticks_msec()

func peer_left(id: int) -> void:
	if state != "Hosting":
		return
	pending.erase(id)
	last_publish.erase(id)
	if players.erase(id):
		broadcast_room()

func connected() -> void:
	if state == "Connecting":
		hello.rpc_id(1,Protocol.VERSION,local_name)

func connection_failed() -> void:
	close_room()
	reject("Connection failed.")

func server_lost() -> void:
	close_room()
	reject("Host disconnected.")

func _process(_delta: float) -> void:
	var now := Time.get_ticks_msec()
	if state == "Connecting" and now-connected_at>HANDSHAKE_MS:
		close_room()
		reject("Connection timed out.")
	if state == "Hosting":
		for id in pending.keys():
			if now-int(pending[id])>HANDSHAKE_MS:
				pending.erase(id)
				transport.disconnect_peer(id)

@rpc("any_peer","call_remote","reliable")
func hello(version: int, display_name: String) -> void:
	if state != "Hosting":
		return
	var id := api.get_remote_sender_id()
	if not pending.has(id):
		return
	if version!=Protocol.VERSION or display_name.length()>128 or players.size()>=Protocol.MAX_PLAYERS:
		denied.rpc_id(id,"Incompatible protocol or full room.")
		pending.erase(id)
		# Client closes after receiving the denial; otherwise timeout/peer cleanup.
		transport.disconnect_peer(id)
		return
	pending.erase(id)
	players[id] = {"name":Protocol.clean_name(display_name),"revision":0,"design":{}}
	broadcast_room()

@rpc("authority","call_remote","reliable")
func denied(message: String) -> void:
	if state=="Connecting":
		close_room()
		reject(message)

func publish(model) -> bool:
	if state not in ["Hosting","Joined"]:
		return reject("Join a room first.")
	var id := local_id()
	if not players.has(id):
		return false
	var payload := JSON.stringify(model.encode())
	var revision: int = players[id]["revision"]
	if state == "Hosting":
		return accept_design(id,revision,payload)
	propose.rpc_id(1,revision,payload)
	return true

@rpc("any_peer","call_remote","reliable")
func propose(expected_revision: int, payload: String) -> void:
	if state != "Hosting":
		return
	var id := api.get_remote_sender_id()
	if players.has(id):
		accept_design(id,expected_revision,payload)

func accept_design(id: int, expected_revision: int, payload: String) -> bool:
	if state!="Hosting" or not players.has(id):
		return false
	var now := Time.get_ticks_msec()
	if now-int(last_publish.get(id,-10000))<PUBLISH_MS:
		return false
	last_publish[id] = now
	var current: int = players[id]["revision"]
	if current!=expected_revision or current>=Protocol.MAX_REVISION:
		if id!=1:
			send_room(id)
		return false
	var design := Protocol.decode_blueprint(payload)
	if design.is_empty():
		return false
	players[id]["design"] = design
	players[id]["revision"] = current+1
	broadcast_room()
	return true

func encode_room() -> String:
	var rows: Array = []
	for id in players:
		var entry: Dictionary = players[id]
		rows.append({"id":id,"name":entry["name"],"revision":entry["revision"],"design":"" if entry["design"].is_empty() else JSON.stringify(entry["design"])})
	return JSON.stringify({"version":Protocol.VERSION,"players":rows})

func send_room(id: int) -> void:
	room_snapshot.rpc_id(id,room_revision,encode_room())

func broadcast_room() -> void:
	room_revision += 1
	for id in players:
		if id!=1:
			send_room(id)
	changed.emit()

@rpc("authority","call_remote","reliable")
func room_snapshot(revision: int, payload: String) -> void:
	if state not in ["Connecting","Joined"] or revision<=received_revision:
		return
	var roster := Protocol.decode_room(payload)
	if roster.is_empty() or not roster.has(api.get_unique_id()):
		return
	players = roster
	received_revision = revision
	state = "Joined"
	error_text = ""
	changed.emit()

func shared_design(id: int) -> Dictionary:
	return players.get(id,{}).get("design",{}).duplicate(true)
