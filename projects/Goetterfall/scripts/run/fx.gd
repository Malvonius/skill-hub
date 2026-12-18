class_name Fx
extends Node2D
## Short-lived effects drawn with _draw: lightning bolts and death puffs. Ignores the darkness.

const BOLT_LIFE := 0.15
const PUFF_LIFE := 0.35
const RING_LIFE := 0.3
const SHOCK_LIFE := 0.55
const WARN_LIFE := 0.6

var _bolts: Array = []  # [from, to, life, seed]
var _puffs: Array = []  # [at, life, color]
var _rings: Array = []  # [at, radius, life, color]
var _numbers: Array = []  # [at, text, life, color]
var _sparks: Array = []  # [at, dir, life]
var _shocks: Array = []  # [at, radius, life, color]: filled flash plus a thick expanding wave
var _warns: Array = []  # [from, to, life]: red lane where a god is about to lunge
var aura_at: Variant = null  # god position (set by the arena each frame), null when none
var aura_color := Color(1.0, 0.4, 0.3)
var tags: Array = []  # [at, text]: elite names, set by the arena each frame
var _aura_t := 0.0
const NUMBER_LIFE := 0.6
const SPARK_LIFE := 0.12
const HIT_LOG_CAP := 48
var log_events := false  # co-op host: keep every call for the next snapshot
var events: Array = []  # [kind, a, b, c]


func _ready() -> void:
	var mat := CanvasItemMaterial.new()
	mat.light_mode = CanvasItemMaterial.LIGHT_MODE_UNSHADED
	material = mat
	z_index = 20


func bolt(from: Vector2, to: Vector2) -> void:
	if log_events:
		events.append([0, from, to, 0])
	_bolts.append([from, to, BOLT_LIFE, randi()])


func puff(at: Vector2, color: Color) -> void:
	if log_events:
		events.append([1, at, color, 0])
	if _puffs.size() < 200:
		_puffs.append([at, PUFF_LIFE, color])


func ring(at: Vector2, radius: float, color: Color) -> void:
	if log_events:
		events.append([2, at, color, radius])
	_rings.append([at, radius, RING_LIFE, color])


## A god's attack: bright flash and a thick shockwave.
func shock(at: Vector2, radius: float, color: Color) -> void:
	if log_events:
		events.append([4, at, color, radius])
	if _shocks.size() < 16:
		_shocks.append([at, radius, SHOCK_LIFE, color])


## Warning lane before a lunge.
func warn(from: Vector2, to: Vector2) -> void:
	if log_events:
		events.append([5, from, to, 0])
	_warns.append([from, to, WARN_LIFE])


## A hit: damage number plus sparks. Co-op logs up to HIT_LOG_CAP events per snapshot.
func hit(at: Vector2, amount: float, dir: Vector2) -> void:
	if log_events and events.size() < HIT_LOG_CAP:
		events.append([3, at, dir, amount])
	number(at, amount, amount > 40.0)
	spark(at, dir)


## Floating damage number.
func number(at: Vector2, amount: float, big: bool) -> void:
	if _numbers.size() < 60:
		_numbers.append([at + Vector2(randf_range(-4, 4), -8), str(roundi(amount)), NUMBER_LIFE,
			Color(1.0, 0.85, 0.3) if big else Color(1, 1, 1)])


## Short bright streaks at a hit, flying away from the attacker (dir).
func spark(at: Vector2, dir: Vector2) -> void:
	if _sparks.size() < 120:
		_sparks.append([at, dir.normalized(), SPARK_LIFE])


## Co-op client: replays effects the host logged.
func replay(list: Array) -> void:
	for e: Variant in list:
		if not (e is Array and e.size() == 4 and e[1] is Vector2):
			continue
		match int(e[0]):
			0:
				if e[2] is Vector2:
					bolt(e[1], e[2])
			1:
				if e[2] is Color:
					puff(e[1], e[2])
			2:
				if e[2] is Color:
					ring(e[1], clampf(float(e[3]), 0.0, 400.0), e[2])
			3:
				if e[2] is Vector2:
					hit(e[1], clampf(float(e[3]), 0.0, 1e7), e[2])
			4:
				if e[2] is Color:
					shock(e[1], clampf(float(e[3]), 0.0, 400.0), e[2])
			5:
				if e[2] is Vector2:
					warn(e[1], e[2])


func step(dt: float) -> void:
	_aura_t += dt
	for s in _shocks:
		s[2] -= dt
	_shocks = _shocks.filter(func(s): return s[2] > 0.0)
	for w in _warns:
		w[2] -= dt
	_warns = _warns.filter(func(w): return w[2] > 0.0)
	for g in _rings:
		g[2] -= dt
	_rings = _rings.filter(func(g): return g[2] > 0.0)
	for b in _bolts:
		b[2] -= dt
	for p in _puffs:
		p[1] -= dt
	for n in _numbers:
		n[2] -= dt
		n[0].y -= 22.0 * dt
	for k in _sparks:
		k[2] -= dt
	_numbers = _numbers.filter(func(n): return n[2] > 0.0)
	_sparks = _sparks.filter(func(k): return k[2] > 0.0)
	_bolts = _bolts.filter(func(b): return b[2] > 0.0)
	_puffs = _puffs.filter(func(p): return p[1] > 0.0)
	queue_redraw()


func _draw() -> void:
	if aura_at != null:  # turning rune circle under the god
		var c := aura_color
		var r := 26.0 + 2.0 * sin(_aura_t * 3.0)
		for k in 12:
			var a0 := _aura_t * 0.8 + k * TAU / 12.0
			c.a = 0.55
			draw_arc(aura_at, r, a0, a0 + 0.32, 4, c, 1.5)
		c.a = 0.25
		draw_circle(aura_at, r - 6.0, c, false, 1.0)
	for w in _warns:
		var a: float = w[2] / WARN_LIFE
		var blink := 0.5 + 0.5 * sin(a * 30.0)
		draw_line(w[0], w[1], Color(1.0, 0.15, 0.1, 0.25 * a), 14.0)
		draw_line(w[0], w[1], Color(1.0, 0.3, 0.2, 0.7 * a * blink), 2.0)
		draw_circle(w[1], 14.0, Color(1.0, 0.2, 0.1, 0.6 * a * blink), false, 2.0)
	for s in _shocks:
		var t: float = 1.0 - s[2] / SHOCK_LIFE
		var c: Color = s[3]
		var rad: float = s[1] * (0.15 + 0.85 * sqrt(t))
		c.a = 0.35 * (1.0 - t) * (1.0 - t)
		draw_circle(s[0], rad * 0.6, c)  # flash
		c.a = 0.9 * (1.0 - t)
		draw_circle(s[0], rad, c, false, 5.0 * (1.0 - t) + 1.0)
		c = Color(1, 1, 1, 0.8 * (1.0 - t))
		draw_circle(s[0], rad * 0.92, c, false, 1.0)
		for k in 10:  # debris flung outward
			var q: Vector2 = s[0] + Vector2.from_angle(k * TAU / 10.0 + s[1]) * rad * 1.05
			draw_rect(Rect2(q - Vector2(1, 1), Vector2(2, 2)), c)
	for k in _sparks:
		var a: float = k[2] / SPARK_LIFE
		var at: Vector2 = k[0]
		var dir: Vector2 = k[1]
		for j in 3:
			var d := dir.rotated((j - 1) * 0.6)
			draw_line(at + d * (2.0 + 6.0 * (1.0 - a)), at + d * (5.0 + 9.0 * (1.0 - a)), Color(1.0, 0.9, 0.6, a), 1.0)
	var font := ThemeDB.fallback_font
	for t in tags:
		draw_string_outline(font, t[0], t[1], HORIZONTAL_ALIGNMENT_CENTER, -1, 8, 3, Color(0.1, 0.02, 0.03))
		draw_string(font, t[0], t[1], HORIZONTAL_ALIGNMENT_CENTER, -1, 8, Color(1.0, 0.78, 0.35))
	for n in _numbers:
		var c: Color = n[3]
		c.a = minf(1.0, n[2] / NUMBER_LIFE * 2.0)
		draw_string_outline(font, n[0], n[1], HORIZONTAL_ALIGNMENT_CENTER, -1, 8, 2, Color(0, 0, 0, c.a))
		draw_string(font, n[0], n[1], HORIZONTAL_ALIGNMENT_CENTER, -1, 8, c)
	for b in _bolts:
		var r := RandomNumberGenerator.new()
		r.seed = b[3]
		var from: Vector2 = b[0]
		var to: Vector2 = b[1]
		var pts := PackedVector2Array([from])
		var side := (to - from).orthogonal().normalized()
		for k in range(1, 5):
			pts.append(from.lerp(to, k / 5.0) + side * r.randf_range(-6.0, 6.0))
		pts.append(to)
		var a: float = b[2] / BOLT_LIFE
		draw_polyline(pts, Color(0.5, 0.7, 1.0, a * 0.3), 5.0)
		draw_polyline(pts, Color(0.75, 0.9, 1.0, a), 2.0)
		draw_polyline(pts, Color(1, 1, 1, a), 1.0)
	for p in _puffs:
		var t: float = 1.0 - p[1] / PUFF_LIFE
		var c: Color = p[2]
		var at: Vector2 = p[0]
		c.a = (1.0 - t) * 0.35
		draw_circle(at, 3.0 + 4.0 * t, c)  # soft core
		c.a = 1.0 - t
		draw_circle(at, 2.0 + 6.0 * t, c, false, 1.0)
		var spin := fmod(at.x * 0.37 + at.y * 0.11, TAU)
		for k in 6:  # shards flung out, falling
			var q := at + Vector2.from_angle(spin + k * TAU / 6.0) * (4.0 + 16.0 * t) + Vector2(0.0, 12.0 * t * t)
			draw_rect(Rect2(q - Vector2(0.75, 0.75), Vector2(1.5, 1.5)), c)
	for g in _rings:
		var t: float = 1.0 - g[2] / RING_LIFE
		var c: Color = g[3]
		c.a = 1.0 - t
		draw_circle(g[0], g[1] * (0.3 + 0.7 * t), c, false, 2.0)
		c.a *= 0.4
		draw_circle(g[0], g[1] * (0.2 + 0.6 * t), c, false, 4.0)
