class_name Sound
extends Node
## Sound effects from a small voice pool (rate-limited, so a horde dying is not a wall of noise)
## and one looping music track that crossfades. Files come from tools/make_sound.py.

const VOICES := 12
const FADE := 1.2
## name -> [volume dB, min seconds between plays]
const SFX := {
	"hit": [-14.0, 0.05], "kill": [-12.0, 0.06], "soul": [-20.0, 0.07], "hurt": [-4.0, 0.2],
	"levelup": [-6.0, 0.2], "coin": [-10.0, 0.08], "tick": [-8.0, 0.0], "win": [-4.0, 0.3],
	"curse": [-4.0, 0.5], "roar": [-2.0, 1.0], "godfall": [-2.0, 1.0],
	"frog": [-16.0, 1.0], "howl": [-16.0, 1.0], "wind": [-14.0, 1.0], "whisper": [-14.0, 1.0],
	"eagle": [-18.0, 1.0], "rumble": [-12.0, 1.0],
}

const LOCAL := ["hurt", "levelup", "frog", "howl", "wind", "whisper", "eagle", "rumble"]

var _voices: Array[AudioStreamPlayer] = []
var _next := 0
var _streams := {}
var _last := {}  # name -> engine time of last play
var _music: Array[AudioStreamPlayer] = []
var _track := ""
var log_events := false  # co-op host: sounds for the next snapshot
var events := PackedStringArray()


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS  # dialogs pause the tree; their sounds must still play
	Save.apply_options()  # makes sure the Music and SFX buses exist
	for k in VOICES:
		var p := AudioStreamPlayer.new()
		p.bus = "SFX"
		add_child(p)
		_voices.append(p)
	for k in 2:
		var m := AudioStreamPlayer.new()
		m.volume_db = -80.0
		m.bus = "Music"
		add_child(m)
		_music.append(m)
	for id: String in SFX:
		_streams[id] = load("res://audio/%s.wav" % id)


func play(id: String, pitch_jitter: float = 0.08) -> void:
	var def: Array = SFX.get(id, [])
	if def.is_empty():
		push_error("Sound.play: unknown sound %s" % id)
		return
	if log_events and not LOCAL.has(id):  # personal or ambient: every machine plays its own
		events.append(id)
	var now := Time.get_ticks_msec() / 1000.0
	if now - float(_last.get(id, -10.0)) < float(def[1]):
		return
	_last[id] = now
	var p := _voices[_next]
	_next = (_next + 1) % VOICES
	p.stream = _streams[id]
	p.volume_db = float(def[0])
	p.pitch_scale = 1.0 + randf_range(-pitch_jitter, pitch_jitter)
	p.play()


## Crossfade to a looping track ("hub", "norse", "greek", "boss"); same track: nothing happens.
func music(track: String) -> void:
	if track == _track:
		return
	_track = track
	var stream: AudioStreamOggVorbis = load("res://audio/music_%s.ogg" % track)
	if stream == null:
		push_error("Sound.music: missing track %s" % track)
		return
	stream.loop = true
	var old := _music[0]
	var new := _music[1]
	_music.reverse()
	new.stream = stream
	new.volume_db = -40.0
	new.play()
	var tw := create_tween().set_parallel()
	tw.tween_property(new, "volume_db", -10.0, FADE)
	tw.tween_property(old, "volume_db", -80.0, FADE)
	tw.chain().tween_callback(old.stop)
