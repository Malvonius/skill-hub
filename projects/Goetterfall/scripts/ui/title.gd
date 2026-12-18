class_name TitleScreen
extends Node2D
## Start menu: night sky, moon, ruined temples and a torch-lit gate drawn in code, a chunky gold
## pixel title and three buttons (descend into the hall, options, quit).

const W := 640.0
const H := 360.0
const PIX := 5.0  # title pixel size
## 5x7 glyphs for the title letters; "Ö" is "O" with dots above.
const GLYPHS := {
	"G": ["01110", "10001", "10000", "10111", "10001", "10001", "01110"],
	"O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
	"T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
	"E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
	"R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
	"F": ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
	"A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
	"L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
}
const TITLE := "GÖTTERFALL"
const GOLD := [Color(1.0, 0.93, 0.62), Color(1.0, 0.84, 0.42), Color(0.98, 0.74, 0.3), Color(0.93, 0.62, 0.22),
	Color(0.85, 0.5, 0.16), Color(0.74, 0.4, 0.12), Color(0.62, 0.32, 0.1)]

var _t := 0.0
var _stars: Array = []  # [pos, phase, size]
var _embers: Array = []  # [pos, vel, life]
var _rng := RandomNumberGenerator.new()
var options: OptionsMenu
var buttons: Array[Button] = []


func _ready() -> void:
	Save.load_game()
	_rng.seed = 7
	for k in 140:
		_stars.append([Vector2(_rng.randf() * W, _rng.randf() * H * 0.62), _rng.randf() * TAU, 1.0 if _rng.randf() < 0.85 else 2.0])
	var sound := Sound.new()
	add_child(sound)
	sound.music("hub")
	var cam := Camera2D.new()
	cam.position = Vector2(W, H) * 0.5
	add_child(cam)
	options = OptionsMenu.new()
	add_child(options)
	_build_menu()


func _build_menu() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.theme = Hud.make_theme()
	layer.add_child(root)
	var box := VBoxContainer.new()
	box.position = Vector2(W * 0.5 - 80, 176)
	box.custom_minimum_size = Vector2(160, 0)
	box.add_theme_constant_override("separation", 4)
	root.add_child(box)
	for entry: Array in [["Abstieg beginnen", _descend], ["Optionen", func() -> void: options.open(false)],
			["Beenden", func() -> void: get_tree().quit()]]:
		var b := Button.new()
		b.text = entry[0]
		b.custom_minimum_size = Vector2(160, 20)
		b.pressed.connect(entry[1])
		box.add_child(b)
		buttons.append(b)
	buttons[0].grab_focus()


func _descend() -> void:
	get_tree().change_scene_to_file("res://scenes/hub.tscn")


func _process(dt: float) -> void:
	_t += dt
	for side in [-1.0, 1.0]:  # embers rise from both torches
		if _rng.randf() < dt * 14.0:
			_embers.append([Vector2(W * 0.5 + side * 44.0 + _rng.randf_range(-3, 3), 256.0), Vector2(_rng.randf_range(-6, 6), -_rng.randf_range(14, 30)), 1.6])
	for e in _embers:
		e[0] += e[1] * dt
		e[2] -= dt
	_embers = _embers.filter(func(e: Array) -> bool: return e[2] > 0.0)
	queue_redraw()


func _draw() -> void:
	_draw_sky()
	_draw_moon(Vector2(86, 62), 24.0)
	_draw_hills(250.0, 34.0, 0.013, Color(0.13, 0.09, 0.17))
	_draw_ruins()
	_draw_hills(286.0, 18.0, 0.021, Color(0.08, 0.06, 0.11))
	_draw_wall()
	_draw_gate()
	_draw_title()
	var sub := "EIN HORDEN-ROGUELITE AUS DEN TRÜMMERN DER GÖTTER"
	draw_string(ThemeDB.fallback_font, Vector2(0, 150), sub, HORIZONTAL_ALIGNMENT_CENTER, W, 9, Color(0.75, 0.72, 0.85))


func _draw_sky() -> void:
	var bands := 24
	for k in bands:
		var f := float(k) / bands
		draw_rect(Rect2(0, f * H, W, H / bands + 1.0), Color(0.06, 0.04, 0.1).lerp(Color(0.2, 0.13, 0.24), f * f))
	for s in _stars:
		var a := 0.45 + 0.55 * absf(sin(_t * 1.3 + float(s[1])))
		draw_rect(Rect2(s[0], Vector2.ONE * float(s[2])), Color(0.9, 0.88, 1.0, a))


func _draw_moon(at: Vector2, r: float) -> void:
	for k in 3:  # soft halo
		draw_circle(at, r + 6.0 - k * 2.0, Color(0.7, 0.7, 0.85, 0.05 + k * 0.03))
	draw_circle(at, r, Color(0.8, 0.8, 0.88))
	draw_circle(at + Vector2(7, 5), r * 0.85, Color(0.64, 0.63, 0.74))  # shaded side
	draw_circle(at, r * 0.82, Color(0.82, 0.82, 0.9))
	for c: Array in [[Vector2(-8, -6), 3.0], [Vector2(4, -10), 2.0], [Vector2(-2, 6), 4.0], [Vector2(9, 2), 2.0]]:
		draw_circle(at + c[0], c[1], Color(0.68, 0.67, 0.78))


func _draw_hills(base: float, amp: float, freq: float, col: Color) -> void:
	var pts := PackedVector2Array([Vector2(0, H)])
	for x in range(0, int(W) + 8, 8):
		pts.append(Vector2(x, base - amp * (0.5 + 0.5 * sin(x * freq + base) * cos(x * freq * 0.37))))
	pts.append(Vector2(W, H))
	draw_colored_polygon(pts, col)


## Broken columns, a temple gable, a dead world-tree and a watchtower with one candle.
func _draw_ruins() -> void:
	var c := Color(0.1, 0.07, 0.13)
	for col: Array in [[40.0, 64.0], [62.0, 40.0], [84.0, 58.0], [548.0, 70.0], [570.0, 46.0], [592.0, 62.0]]:
		draw_rect(Rect2(col[0], 262.0 - col[1], 10, col[1]), c)
		draw_rect(Rect2(col[0] - 2, 262.0 - col[1], 14, 4), c)
	draw_colored_polygon(PackedVector2Array([Vector2(534, 196), Vector2(571, 176), Vector2(608, 196)]), c)
	var trunk := Vector2(140, 262)
	draw_line(trunk, trunk + Vector2(4, -70), c, 6.0)
	for br: Array in [[Vector2(4, -50), Vector2(-26, -76)], [Vector2(4, -62), Vector2(30, -88)], [Vector2(4, -70), Vector2(0, -96)]]:
		draw_line(trunk + br[0], trunk + br[1], c, 3.0)
	draw_rect(Rect2(470, 206, 16, 56), c)
	draw_rect(Rect2(476, 220, 3, 4), Color(1.0, 0.75, 0.35, 0.6 + 0.4 * sin(_t * 3.0)))


func _draw_wall() -> void:
	draw_rect(Rect2(0, 262, W, H - 262), Color(0.16, 0.14, 0.2))
	for row in 10:
		var y := 262.0 + row * 10.0
		var shift := 10.0 if row % 2 == 1 else 0.0
		for x in range(-20, int(W) + 20, 20):
			draw_rect(Rect2(x + shift + 1, y + 1, 18, 8), Color(0.22, 0.2, 0.27) if (x / 20 + row) % 3 else Color(0.19, 0.17, 0.24))


func _draw_gate() -> void:
	var cx := W * 0.5
	var glow := 0.75 + 0.25 * sin(_t * 9.0) * sin(_t * 5.3)
	for side in [-1.0, 1.0]:
		var at := Vector2(cx + side * 44.0, 258.0)
		for k in 5:
			draw_circle(at, 46.0 - k * 8.0, Color(1.0, 0.5, 0.2, 0.035 * glow * (k + 1)))
	draw_rect(Rect2(cx - 38, 262, 76, H - 262), Color(0.03, 0.02, 0.05))
	for k in 8:  # stairs into the dark
		var w := 56.0 - k * 3.0
		draw_rect(Rect2(cx - w * 0.5, 350.0 - k * 10.0, w, 3), Color(0.15, 0.13, 0.19, 1.0 - k * 0.11))
	for side in [-1.0, 1.0]:
		draw_rect(Rect2(cx + side * 40.0 - 4.0, 262, 8, H - 262), Color(0.3, 0.27, 0.36))
		var at := Vector2(cx + side * 44.0, 262.0)
		draw_rect(Rect2(at + Vector2(-3, -2), Vector2(6, 6)), Color(0.3, 0.2, 0.15))
		draw_circle(at + Vector2(0, -5), 3.5 * glow, Color(1.0, 0.55, 0.2))
		draw_circle(at + Vector2(0, -6), 2.0 * glow, Color(1.0, 0.9, 0.5))
	var blink := 0.0 if fmod(_t, 4.0) < 0.15 else 1.0
	for e: Vector2 in [Vector2(cx - 4, 300), Vector2(cx + 4, 300)]:  # something waits below
		draw_rect(Rect2(e, Vector2(2, 1)), Color(1.0, 0.15, 0.1, blink))
	for e in _embers:
		draw_rect(Rect2(e[0], Vector2.ONE), Color(1.0, 0.6, 0.25, float(e[2]) / 1.6))


func _draw_title() -> void:
	var width := TITLE.length() * 6 - 1
	var origin := Vector2(round((W - width * PIX) * 0.5), 62.0)
	for shadow in [true, false]:
		var x := 0
		for ch in TITLE:
			var glyph: Array = GLYPHS["O" if ch == "Ö" else ch]
			for row in glyph.size():
				for col in 5:
					if glyph[row][col] != "1":
						continue
					var p := origin + Vector2(x + col, row) * PIX
					if shadow:
						draw_rect(Rect2(p + Vector2.ONE * PIX * 0.6, Vector2.ONE * PIX), Color(0.18, 0.08, 0.04))
					else:
						draw_rect(Rect2(p, Vector2.ONE * PIX), GOLD[row])
						draw_rect(Rect2(p, Vector2(PIX, 1)), Color(1, 1, 1, 0.25))
			if ch == "Ö" and not shadow:
				for dx in [1, 3]:
					draw_rect(Rect2(origin + Vector2(x + dx, -2) * PIX, Vector2.ONE * PIX), GOLD[0])
			x += 6
