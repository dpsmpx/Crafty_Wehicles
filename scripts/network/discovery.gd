extends RefCounted
const Protocol = preload("res://scripts/network/protocol.gd")
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const PORT := 26741
const TTL := 4500
const MAX_ROOMS := 32
const MAGIC := "CraftyVehicles-LAN"
const MAX_PACKET := 512
var socket := PacketPeerUDP.new()
var rooms: Dictionary = {}
var hosting := false
var scanning := false
var next_query := 0
var scan_until := 0
var game_port := 0
var last_reply: Dictionary = {}
var nonce := 0

func close() -> void:
	socket.close()
	rooms.clear()
	last_reply.clear()
	hosting = false
	scanning = false

func advertise(port: int, discovery_port: int = PORT) -> bool:
	close()
	if socket.bind(discovery_port,"0.0.0.0")!=OK:
		return false
	hosting = true
	game_port = port
	return true

func scan(now: int, destination: String = "255.255.255.255", discovery_port: int = PORT) -> bool:
	close()
	if socket.bind(0,"0.0.0.0")!=OK:
		return false
	socket.set_broadcast_enabled(true)
	if socket.set_dest_address(destination,discovery_port)!=OK:
		close()
		return false
	nonce = randi_range(1,2147483647)
	scanning = true
	next_query = now
	scan_until = now+6000
	return true

static func encode(data: Dictionary) -> PackedByteArray:
	return JSON.stringify(data).to_utf8_buffer()

static func parse(data: PackedByteArray) -> Dictionary:
	if data.size()==0 or data.size()>MAX_PACKET:
		return {}
	var parsed: Variant = JSON.parse_string(data.get_string_from_utf8())
	if not parsed is Dictionary or parsed.get("magic")!=MAGIC or parsed.get("version")!=Protocol.VERSION or not Blueprint.integer_in(parsed.get("nonce"),1,2147483647):
		return {}
	return parsed

func poll(now: int, name: String = "", count: int = 0, busy: bool = false) -> bool:
	var changed := false
	if scanning and now>=scan_until:
		scanning = false
		socket.close()
		changed = true
	if scanning and now>=next_query:
		socket.put_packet(encode({"magic":MAGIC,"version":Protocol.VERSION,"type":"query","nonce":nonce}))
		next_query = now+1000
	if hosting or scanning:
		for i in range(mini(socket.get_available_packet_count(),32)):
			var data := parse(socket.get_packet())
			var ip := socket.get_packet_ip()
			var port := socket.get_packet_port()
			if data.is_empty() or not Protocol.valid_address(ip):
				continue
			if hosting and data.get("type")=="query":
				if now-int(last_reply.get(ip,-10000))<200:
					continue
				if last_reply.size()>=64 and not last_reply.has(ip):
					continue
				last_reply[ip] = now
				socket.set_dest_address(ip,port)
				socket.put_packet(encode({"magic":MAGIC,"version":Protocol.VERSION,"type":"room","nonce":data["nonce"],"port":game_port,"name":Protocol.clean_name(name),"players":count,"busy":busy}))
			elif scanning and data.get("type")=="room" and int(data["nonce"])==nonce:
				if not Blueprint.integer_in(data.get("port"),1024,65535) or not Blueprint.integer_in(data.get("players"),1,Protocol.MAX_PLAYERS) or not data.get("name") is String or data["name"].length()>24 or not data.get("busy") is bool:
					continue
				var key := ip+":"+str(int(data["port"]))
				if rooms.size()>=MAX_ROOMS and not rooms.has(key):
					continue
				var entry := {"address":ip,"port":int(data["port"]),"name":Protocol.clean_name(data["name"]),"players":int(data["players"]),"busy":data["busy"],"seen":now}
				var previous: Dictionary = rooms.get(key,{})
				changed = changed or previous.is_empty() or previous.get("name")!=entry["name"] or previous.get("players")!=entry["players"] or previous.get("busy")!=entry["busy"]
				rooms[key] = entry
	for key in rooms.keys():
		if now-int(rooms[key]["seen"])>TTL:
			rooms.erase(key)
			changed = true
	for key in last_reply.keys():
		if now-int(last_reply[key])>TTL:
			last_reply.erase(key)
	return changed
