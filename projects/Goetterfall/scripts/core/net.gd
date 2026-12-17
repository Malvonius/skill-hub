class_name NetSession
extends Node
## Online co-op session (autoload "Net", reach it with NetSession.get_net()): ENet host or client, the lobby roster and the run start.
## The host runs the game; see Coop for what happens inside a run.

signal roster_changed
signal closed(reason: String)  # connection failed or lost; the session is over

const PORT := 7777
const MAX_PLAYERS := 4

var roster := {}  # peer id -> {"hero": String, "meta": Dictionary (rune bonus)}
var in_run := false
var loaded := {}  # host: peer id -> true once its arena is running


## The autoload, or null (tests run without it).
static func get_net() -> NetSession:
	var tree := Engine.get_main_loop() as SceneTree
	return tree.root.get_node_or_null(^"Net") as NetSession if tree != null else null


func _ready() -> void:
	multiplayer.peer_connected.connect(_on_peer_connected)
	multiplayer.peer_disconnected.connect(_on_peer_disconnected)
	multiplayer.connected_to_server.connect(func() -> void: _hello.rpc_id(1, Save.next_character, Save.hero_meta(_hero_or_default(Save.next_character))))
	multiplayer.connection_failed.connect(func() -> void: _close("Verbindung fehlgeschlagen"))
	multiplayer.server_disconnected.connect(func() -> void: _close("Verbindung zum Host verloren"))


func active() -> bool:
	return multiplayer.has_multiplayer_peer() and not multiplayer.multiplayer_peer is OfflineMultiplayerPeer


func is_host() -> bool:
	return active() and multiplayer.is_server()


func host(port: int = PORT) -> Error:
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_server(port, MAX_PLAYERS - 1)
	if err != OK:
		return err
	multiplayer.multiplayer_peer = peer
	roster = {1: {"hero": _hero_or_default(Save.next_character), "meta": Save.hero_meta(_hero_or_default(Save.next_character))}}
	in_run = false
	roster_changed.emit()
	return OK


func join(address: String, port: int = PORT) -> Error:
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_client(address.strip_edges(), port)
	if err != OK:
		return err
	multiplayer.multiplayer_peer = peer
	roster = {}
	in_run = false
	return OK


func leave() -> void:
	if active():
		multiplayer.multiplayer_peer.close()
	multiplayer.multiplayer_peer = OfflineMultiplayerPeer.new()
	roster = {}
	in_run = false
	roster_changed.emit()


## Peer ids in slot order (host first).
func ids() -> Array:
	var out := roster.keys()
	out.sort()
	return out


func set_hero(id: String) -> void:
	Save.next_character = id
	if is_host():
		_hello(id, Save.hero_meta(id))
	elif active():
		_hello.rpc_id(1, id, Save.hero_meta(id))


## Host: everyone into the arena with the current roster.
func start_run() -> void:
	if is_host() and not in_run:
		_start.rpc(roster)


## Back in the hall: the host's lobby takes new players again.
func lobby_open() -> void:
	in_run = false
	if is_host():
		(multiplayer.multiplayer_peer as ENetMultiplayerPeer).refuse_new_connections = false


func _on_peer_connected(id: int) -> void:
	if is_host() and (in_run or roster.size() >= MAX_PLAYERS):
		multiplayer.multiplayer_peer.disconnect_peer(id)


func _on_peer_disconnected(id: int) -> void:
	if is_host() and roster.erase(id):
		_sync.rpc(roster)
		roster_changed.emit()


func _close(reason: String) -> void:
	leave()
	closed.emit(reason)


static func _hero_or_default(id: String) -> String:
	return id if GameData.CHARACTERS.has(id) else "sigrun"


## A player announces (or changes) its hero. Checked here: the data comes from the network.
@rpc("any_peer", "reliable")
func _hello(hero: Variant, meta: Variant) -> void:
	if not is_host():
		return
	var id := multiplayer.get_remote_sender_id()
	if id == 0:
		id = 1  # called directly by the host
	if (in_run and not roster.has(id)) or (not roster.has(id) and roster.size() >= MAX_PLAYERS):
		return
	roster[id] = {"hero": _hero_or_default(str(hero)), "meta": clean_meta(meta)}
	_sync.rpc(roster)
	roster_changed.emit()


## Rune bonuses from another machine: text keys and plain numbers in a sane range only.
static func clean_meta(meta: Variant) -> Dictionary:
	var out := {}
	if meta is Dictionary:
		for k: Variant in meta:
			var v: Variant = meta[k]
			if k is String and (v is float or v is int):
				out[k] = clampf(float(v), -1.0, 100.0)
	return out


@rpc("authority", "reliable")
func _sync(r: Dictionary) -> void:
	roster = r
	roster_changed.emit()


## Client: its arena is up, the host may send it snapshots and dialogs now.
func report_loaded() -> void:
	_loaded.rpc_id(1)


@rpc("any_peer", "reliable")
func _loaded() -> void:
	if is_host() and roster.has(multiplayer.get_remote_sender_id()):
		loaded[multiplayer.get_remote_sender_id()] = true


@rpc("authority", "call_local", "reliable")
func _start(r: Dictionary) -> void:
	roster = r
	in_run = true
	loaded = {1: true}
	if is_host():
		(multiplayer.multiplayer_peer as ENetMultiplayerPeer).refuse_new_connections = true
	get_tree().paused = false
	get_tree().change_scene_to_file("res://scenes/main.tscn")
