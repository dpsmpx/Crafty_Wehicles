extends Node

const SnapshotCodec = preload("res://scripts/network/snapshot_codec.gd")
const SharedBuild = preload("res://scripts/network/shared_build.gd")
const Discovery = preload("res://scripts/network/discovery.gd")
const DriveWorld = preload("res://scripts/network/drive_world.gd")
const Protocol = preload("res://scripts/network/protocol.gd")
signal changed
signal drive_changed
signal discovery_changed
signal build_changed
signal race_completed(track: String, result: Dictionary, participants: int)
signal mission_completed(mode: String, result: Dictionary)
var mission_record_emitted := false
var shared_build = null
var build_token := 0
var build_revision := 0
var build_payload: Dictionary = {}
var build_waiting := false
var build_message := ""
var build_author := 0
var build_last: Dictionary = {}
var build_request_at := 0
const BUILD_INTERVAL := 100
var discovery = Discovery.new()
var discovery_error := false
var rtt_ms := -1.0
var rtt_jitter := 0.0
var ping_sent := -1
var next_ping := 0
var last_ping: Dictionary = {}
var drive: Node3D
var epoch := 0
var drive_epoch := 0
var input_sequence := 0
var input_elapsed := 0.0
var snapshot_elapsed := 0.0
var snapshot_tick := 0
var snapshot_bytes := 0
var snapshot_peak_bytes := 0
var physics_cost_us := 0.0
var codec_cost_us := 0.0
var invalid_snapshots := 0
var race_elapsed := 0.0
var race_final_sent := false
var battle_elapsed := 0.0
var battle_final_sent := false
var freight_final_sent := false
var race_record_emitted := false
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
	discovery_error = not discovery.advertise(port)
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
	discovery.close()
	discovery_error = false
	rtt_ms = -1.0
	rtt_jitter = 0.0
	ping_sent = -1
	next_ping = 0
	last_ping.clear()
	end_drive()
	clear_build()
	build_token = 0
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
	drive_epoch = 0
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
	last_ping.erase(id)
	build_last.erase(id)
	if players.erase(id):
		if is_instance_valid(drive):
			drive.remove_player(id)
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
	if discovery.poll(now,local_name,players.size(),is_instance_valid(drive)):
		discovery_changed.emit()
	if build_waiting and now-build_request_at>5000:
		build_waiting = false
		build_message = "Edit acknowledgement timed out."
		build_changed.emit()
	if state=="Joined" and now>=next_ping:
		ping_sent = now
		next_ping = now+1000
		ping.rpc_id(1,now)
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
	if is_instance_valid(drive) or version!=Protocol.VERSION or display_name.length()>128 or players.size()>=Protocol.MAX_PLAYERS:
		denied.rpc_id(id,"Incompatible protocol or full room.")
		pending.erase(id)
		# Client closes after receiving the denial; otherwise timeout/peer cleanup.
		transport.disconnect_peer(id)
		return
	pending.erase(id)
	players[id] = {"name":Protocol.clean_name(display_name),"revision":0,"design":{}}
	broadcast_room()
	if building():
		send_build(id)

@rpc("authority","call_remote","reliable")
func denied(message: String) -> void:
	if state=="Connecting":
		close_room()
		reject(message)

func publish(model) -> bool:
	if is_instance_valid(drive):
		return reject("Stop driving before sharing.")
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
	if state!="Hosting" or is_instance_valid(drive) or not players.has(id):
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
	if is_instance_valid(drive):
		for id in drive.cars.keys():
			if not roster.has(id):
				drive.remove_player(id)
	players = roster
	received_revision = revision
	state = "Joined"
	error_text = ""
	changed.emit()

func shared_design(id: int) -> Dictionary:
	return players.get(id,{}).get("design",{}).duplicate(true)

func start_drive(mode: String = "sandbox") -> bool:
	if state!="Hosting" or is_instance_valid(drive) or building() or mode not in ["sandbox","circuit","sprint","pvp","teams","capture","coop_freight"]:
		return false
	if mode in ["teams","capture"] and players.size()!=4:
		return reject("Teams require four players.")
	if mode!="sandbox" and players.size()<2:
		return reject("Competition requires two players.")
	for entry in players.values():
		if not DriveWorld.eligible(entry["design"]):
			return reject("All players need a compact valid vehicle.")
	epoch += 1
	if not create_drive(epoch,mode):
		return reject("Could not start driving.")
	for id in players:
		if id!=1:
			begin_drive.rpc_id(id,epoch,mode)
	return true

func create_drive(token: int, mode: String = "sandbox") -> bool:
	var session := DriveWorld.new()
	add_child(session)
	if not session.setup(players,state=="Hosting",mode,local_id()):
		remove_child(session)
		session.queue_free()
		return false
	drive = session
	drive_epoch = token
	input_sequence = 0
	input_elapsed = 0.0
	snapshot_elapsed = 0.0
	snapshot_tick = 0
	snapshot_bytes = 0
	snapshot_peak_bytes = 0
	physics_cost_us = 0.0
	codec_cost_us = 0.0
	invalid_snapshots = 0
	race_elapsed = 0.0
	race_final_sent = false
	race_record_emitted = false
	mission_record_emitted = false
	battle_elapsed = 0.0
	battle_final_sent = false
	freight_final_sent = false
	drive_changed.emit()
	return true

@rpc("authority","call_remote","reliable")
func begin_drive(token: int, mode: String) -> void:
	if state=="Joined" and not is_instance_valid(drive) and token>drive_epoch and mode in ["sandbox","circuit","sprint","pvp","teams","capture","coop_freight"]:
		create_drive(token,mode)

func stop_drive() -> void:
	if state!="Hosting" or not is_instance_valid(drive):
		return
	for id in players:
		if id!=1:
			finish_drive.rpc_id(id,drive_epoch)
	end_drive()

@rpc("authority","call_remote","reliable")
func finish_drive(token: int) -> void:
	if token==drive_epoch:
		end_drive()

func end_drive() -> void:
	if is_instance_valid(drive):
		remove_child(drive)
		drive.queue_free()
		drive = null
		drive_changed.emit()

func submit_input(throttle: float, steer: float, brake: bool, delta: float, fire: bool = false) -> void:
	if not is_instance_valid(drive):
		return
	input_elapsed += delta
	if state=="Joined" and input_elapsed+0.000001<0.05:
		return
	input_elapsed = maxf(0.0,input_elapsed-0.05) if state=="Joined" else 0.0
	input_sequence += 1
	if state=="Hosting":
		drive.accept_input(1,input_sequence,throttle,steer,brake,Time.get_ticks_msec(),true,fire)
	elif state=="Joined":
		drive_input.rpc_id(1,drive_epoch,input_sequence,throttle,steer,brake,fire)

@rpc("any_peer","call_remote","unreliable_ordered")
func drive_input(token: int, seq: int, throttle: float, steer: float, brake: bool, fire: bool) -> void:
	if state=="Hosting" and is_instance_valid(drive) and token==drive_epoch:
		drive.accept_input(api.get_remote_sender_id(),seq,throttle,steer,brake,Time.get_ticks_msec(),false,fire)

@rpc("authority","call_remote","unreliable_ordered")
func drive_snapshot(token: int, tick: int, payload: PackedByteArray) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and tick>drive.last_tick:
		var start:=Time.get_ticks_usec()
		var decoded:=SnapshotCodec.decode(payload)
		if decoded.is_empty() or not drive.receive_snapshot(tick,decoded["rows"]):
			invalid_snapshots+=1
			return
		codec_cost_us=lerpf(codec_cost_us,float(Time.get_ticks_usec()-start),0.1)
		snapshot_bytes=payload.size()
		snapshot_peak_bytes=maxi(snapshot_peak_bytes,snapshot_bytes)

func _physics_process(delta: float) -> void:
	if not is_instance_valid(drive):
		return
	if state=="Hosting":
		var started:=Time.get_ticks_usec()
		drive.step_host(delta,Time.get_ticks_msec())
		physics_cost_us=lerpf(physics_cost_us,float(Time.get_ticks_usec()-started),0.05)
		if is_instance_valid(drive.race) and not race_final_sent:
			race_elapsed+=delta
			if race_elapsed>=0.25 or drive.race.ended:
				race_elapsed=0
				var result: Dictionary=drive.race.snapshot()
				for id in players:
					if id!=1:
						race_snapshot.rpc_id(id,drive_epoch,result)
				race_final_sent=drive.race.ended
				if race_final_sent:
					emit_race_result()
		if is_instance_valid(drive.battle) and not battle_final_sent:
			battle_elapsed+=delta
			if battle_elapsed>=0.25 or drive.battle.ended:
				battle_elapsed=0
				var state_data: Dictionary=drive.battle.snapshot()
				for id in players:
					if id!=1:
						battle_snapshot.rpc_id(id,drive_epoch,state_data)
				battle_final_sent=drive.battle.ended
				if battle_final_sent:
					emit_mission_result()
		snapshot_elapsed += delta
		if snapshot_elapsed+0.000001>=1.0/15.0:
			snapshot_elapsed = maxf(0.0,snapshot_elapsed-1.0/15.0)
			snapshot_tick += 1
			var encoding_start:=Time.get_ticks_usec()
			var packet:=SnapshotCodec.encode(drive.snapshot())
			codec_cost_us=lerpf(codec_cost_us,float(Time.get_ticks_usec()-encoding_start),0.1)
			snapshot_bytes=packet.size()
			snapshot_peak_bytes=maxi(snapshot_peak_bytes,snapshot_bytes)
			var events: Array=drive.battle.take_events() if is_instance_valid(drive.battle) else []
			var freight_data: Dictionary=drive.freight.snapshot() if is_instance_valid(drive.freight) and not freight_final_sent else {}
			for id in players:
				if id!=1:
					if not packet.is_empty():
						drive_snapshot.rpc_id(id,drive_epoch,snapshot_tick,packet)
					if not events.is_empty():
						battle_events.rpc_id(id,drive_epoch,snapshot_tick,events)
					if not freight_data.is_empty():
						if drive.freight.blocked():
							freight_final.rpc_id(id,drive_epoch,snapshot_tick,freight_data)
						else:
							freight_frame.rpc_id(id,drive_epoch,snapshot_tick,freight_data)
			if not freight_data.is_empty() and drive.freight.blocked():
				freight_final_sent=true
				emit_mission_result()
	else:
		drive.interpolate(delta)

func submit_action(command: String) -> bool:
	if not is_instance_valid(drive):
		return false
	if state=="Hosting":
		return drive.action(1,command,Time.get_ticks_msec())
	if state=="Joined":
		drive_action.rpc_id(1,drive_epoch,command)
		return true
	return false

@rpc("any_peer","call_remote","reliable")
func drive_action(token: int, command: String) -> void:
	if state=="Hosting" and is_instance_valid(drive) and token==drive_epoch and command.length()<=20:
		drive.action(api.get_remote_sender_id(),command,Time.get_ticks_msec())

func search_lan() -> bool:
	if state!="Offline":
		return false
	discovery_error = not discovery.scan(Time.get_ticks_msec())
	discovery_changed.emit()
	return not discovery_error

@rpc("any_peer","call_remote","unreliable")
func ping(token: int) -> void:
	if state!="Hosting":
		return
	var id := api.get_remote_sender_id()
	var now := Time.get_ticks_msec()
	if not players.has(id) or now-int(last_ping.get(id,-10000))<500:
		return
	last_ping[id] = now
	pong.rpc_id(id,token)

@rpc("authority","call_remote","unreliable")
func pong(token: int) -> void:
	if state!="Joined" or token!=ping_sent or token<0:
		return
	var sample := float(Time.get_ticks_msec()-token)
	if sample<0 or sample>5000:
		return
	if rtt_ms<0:
		rtt_ms = sample
	else:
		rtt_jitter = lerpf(rtt_jitter,absf(sample-rtt_ms),0.2)
		rtt_ms = lerpf(rtt_ms,sample,0.2)
	ping_sent = -1

func building() -> bool:
	return build_revision>0

func start_build(model) -> bool:
	if state!="Hosting" or is_instance_valid(drive) or building():
		return false
	var session = SharedBuild.new()
	if not session.setup(model.encode()):
		return false
	epoch += 1
	build_token = epoch
	shared_build = session
	build_revision = session.revision
	build_payload = session.model.encode()
	build_author = 1
	build_message = ""
	broadcast_build()
	return true

func clear_build() -> void:
	var was_active := building()
	shared_build = null
	build_revision = 0
	build_payload = {}
	build_waiting = false
	build_message = ""
	build_author = 0
	build_last.clear()
	if was_active:
		build_changed.emit()

func stop_build() -> void:
	if state!="Hosting" or not building():
		return
	for id in players:
		if id!=1:
			build_finished.rpc_id(id,build_token)
	clear_build()

@rpc("authority","call_remote","reliable")
func build_finished(token: int) -> void:
	if token==build_token:
		clear_build()

func send_build(id: int) -> void:
	build_snapshot.rpc_id(id,build_token,build_revision,JSON.stringify(build_payload),build_author)

func broadcast_build() -> void:
	for id in players:
		if id!=1:
			send_build(id)
	build_changed.emit()

@rpc("authority","call_remote","reliable")
func build_snapshot(token: int, revision: int, payload: String, author: int) -> void:
	if state!="Joined" or token<build_token or revision<=0 or revision>Protocol.MAX_REVISION or (token==build_token and (not building() or revision<build_revision)):
		return
	var design := Protocol.decode_blueprint(payload)
	if design.is_empty():
		return
	var own_pending := build_waiting and author==local_id()
	build_token = token
	build_revision = revision
	build_payload = design
	build_author = author
	if own_pending:
		build_waiting = false
		build_message = ""
	build_changed.emit()

func submit_build(op: Dictionary, expected: int = -1) -> bool:
	if not building() or build_waiting:
		return false
	var revision := build_revision if expected<0 else expected
	var payload := JSON.stringify(op)
	if state=="Hosting":
		return accept_build(1,revision,payload)
	if state=="Joined":
		build_waiting = true
		build_message = ""
		build_request_at = Time.get_ticks_msec()
		build_proposal.rpc_id(1,build_token,revision,payload)
		build_changed.emit()
		return true
	return false

@rpc("any_peer","call_remote","reliable")
func build_proposal(token: int, revision: int, payload: String) -> void:
	if state=="Hosting" and building() and token==build_token:
		accept_build(api.get_remote_sender_id(),revision,payload)

func accept_build(id: int, revision: int, payload: String) -> bool:
	if state!="Hosting" or not building() or not players.has(id):
		return false
	var now := Time.get_ticks_msec()
	var allowed := now-int(build_last.get(id,-10000))>=BUILD_INTERVAL
	if allowed:
		build_last[id] = now
	if not allowed or not shared_build.apply(revision,payload,id==1):
		var message := "Edit conflict; retry on current revision." if revision!=build_revision else "Edit rejected."
		if id!=1:
			send_build(id)
			build_rejected.rpc_id(id,build_token,message)
		else:
			build_message = message
			build_changed.emit()
		return false
	build_revision = shared_build.revision
	build_payload = shared_build.model.encode()
	build_author = id
	build_waiting = false
	build_message = ""
	broadcast_build()
	return true

@rpc("authority","call_remote","reliable")
func build_rejected(token: int, message: String) -> void:
	if building() and token==build_token:
		build_waiting = false
		build_message = message
		build_changed.emit()

@rpc("authority","call_remote","reliable")
func race_snapshot(token: int, result: Dictionary) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and is_instance_valid(drive.race):
		if drive.race.receive(result) and drive.race.ended:
			emit_race_result()

func emit_race_result() -> void:
	if race_record_emitted or not is_instance_valid(drive) or not is_instance_valid(drive.race) or not drive.race.ended:
		return
	var own: Dictionary = drive.race.entries.get(local_id(),{})
	if own.is_empty() or own.get("state") not in ["finished","dnf"]:
		return
	race_record_emitted = true
	race_completed.emit(drive.race.track,own.duplicate(true),drive.race.entries.size())

@rpc("authority","call_remote","reliable")
func battle_snapshot(token: int, data: Dictionary) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and is_instance_valid(drive.battle):
		if drive.battle.receive(data,drive.visuals) and drive.battle.ended:
			emit_mission_result()

@rpc("authority","call_remote","unreliable")
func battle_events(token: int, tick: int, events: Array) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and is_instance_valid(drive.battle):
		drive.battle.receive_events(tick,events)

@rpc("authority","call_remote","unreliable")
func freight_frame(token: int, tick: int, data: Dictionary) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and is_instance_valid(drive.freight):
		drive.freight.receive(tick,data)

@rpc("authority","call_remote","reliable")
func freight_final(token: int, tick: int, data: Dictionary) -> void:
	if state=="Joined" and is_instance_valid(drive) and token==drive_epoch and is_instance_valid(drive.freight) and (data.get("finished")==true or data.get("failed")==true):
		if drive.freight.receive(tick,data) and drive.freight.blocked():
			emit_mission_result()

func emit_mission_result() -> void:
	if mission_record_emitted or not is_instance_valid(drive):
		return
	var result: Dictionary = {}
	if is_instance_valid(drive.battle) and drive.battle.ended:
		var b: Node3D=drive.battle
		var own: Dictionary=b.entries.get(local_id(),{})
		if own.is_empty():
			return
		var draw: bool=b.winner==0 and b.winning_team==0
		var won: bool=b.winner==local_id() or (b.teams and b.winning_team==own["team"])
		result={"outcome":"draw" if draw else ("win" if won else "loss"),"time":b.elapsed,"integrity":0.0}
	elif is_instance_valid(drive.freight) and drive.freight.blocked():
		var cargo: Node3D=drive.freight
		var condition:=100.0
		for row in cargo.rows:
			condition=minf(condition,float(row["integrity"]))
		result={"outcome":"win" if cargo.finished else "loss","time":cargo.elapsed,"integrity":condition}
	if result.is_empty():
		return
	mission_record_emitted=true
	mission_completed.emit(drive.mode,result)
