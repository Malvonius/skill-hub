class_name StageMap
extends Node2D
## A stage's fixed arena: walled bounds, obstacles that block heroes and enemies, hazard pools
## and three landmarks. Built from the realm index alone, so every co-op peer builds the same map.

const HALF := 1800.0  # bounds are [-HALF, HALF] on both axes
const CELL := 64.0
const PAD := 8.0  # widest walker radius, baked into the collision cells
const CLEAR := 170.0  # empty circle around the start
const HAZARD_COUNT := 22
const LANDMARK_RING := 1000.0
const LANDMARK_TOUCH := 22.0

var obstacles: Array[Vector3] = []  # x, y, radius
var hazards: Array[Vector3] = []  # x, y, radius
var springs: Array[Vector3] = []  # healing pools: x, y, radius
var _flames: Array[PointLight2D] = []
var _t := 0.0
var hazard_defs: Array[Dictionary] = []  # per pool, parallel to hazards
var landmarks: Array[Dictionary] = []  # {"kind", "pos", "node", "used"}
var _cells := {}  # cell key -> PackedInt32Array of obstacle indices touching that cell (+PAD)
var _glow_tex: GradientTexture2D


static func bounds() -> Rect2:
	return Rect2(-HALF, -HALF, HALF * 2.0, HALF * 2.0)


## Deterministic layout for realm (same seed on every peer): groves, ruined walls, pools, landmarks.
func build(realm: int) -> void:
	clear()
	var def: Dictionary = GameData.REALMS[realm]["map"]
	var rng := RandomNumberGenerator.new()
	rng.seed = 7919 * (realm + 1)
	var kinds: Array = def["obstacles"]
	for k in 3:
		var at := Vector2.from_angle(realm * 0.7 + k * TAU / 3.0) * LANDMARK_RING
		landmarks.append({"kind": GameData.LANDMARKS.keys()[k], "pos": at, "node": null, "used": false})
	for g in 68:  # groves / rubble fields
		var c := _free_point(rng, 60.0)
		var kind: String = kinds[g % kinds.size()]
		for i in rng.randi_range(3, 7):
			_add_obstacle(kind, c + Vector2.from_angle(rng.randf() * TAU) * rng.randf_range(0.0, 70.0))
	for w in 16:  # broken walls with a gap to slip through
		var start := _free_point(rng, 0.0)
		var dir := Vector2.from_angle(rng.randf() * TAU)
		var gap := rng.randi_range(3, 7)
		for i in rng.randi_range(9, 14):
			if i != gap and i != gap + 1:
				_add_obstacle(kinds[0], start + dir * i * 22.0)
	for i in HAZARD_COUNT:
		var c := _free_point(rng, 120.0)
		hazards.append(Vector3(c.x, c.y, rng.randf_range(40.0, 90.0)))
		hazard_defs.append(GameData.HAZARDS[def["hazard2" if i % 3 == 2 else "hazard"]])  # every third pool is the realm's second hazard
	for i in 7:
		var c := _free_point(rng, 100.0)
		springs.append(Vector3(c.x, c.y, 30.0))
	for l in landmarks:  # fire bowls flank each landmark
		for side: float in [-1.0, 1.0]:
			_add_obstacle("brazier", l["pos"] + Vector2(side * 60.0, 10.0))
	for i in 32:
		_add_obstacle("brazier", _free_point(rng, 40.0))
	_build_visuals(kinds[0])


func clear() -> void:
	for c in get_children():
		c.queue_free()
	obstacles.clear()
	hazards.clear()
	hazard_defs.clear()
	springs.clear()
	_flames.clear()
	landmarks.clear()
	_cells.clear()


## Pushes a walker of radius r out of obstacles and back inside the bounds.
func resolve(p: Vector2, r: float) -> Vector2:
	var list: PackedInt32Array = _cells.get(_key(p), PackedInt32Array())
	for i in list:
		var o := obstacles[i]
		var d := p - Vector2(o.x, o.y)
		var min_d := o.z + r
		var l2 := d.length_squared()
		if l2 < min_d * min_d:
			p = Vector2(o.x, o.y) + (d / sqrt(l2) if l2 > 0.0001 else Vector2.RIGHT) * min_d
	return p.clamp(Vector2(-HALF + r, -HALF + r), Vector2(HALF - r, HALF - r))


func blocked(p: Vector2, r: float) -> bool:
	return resolve(p, r) != p


## The hazard pool under p, or an empty dictionary.
func hazard_at(p: Vector2) -> Dictionary:
	for i in hazards.size():
		var h := hazards[i]
		if p.distance_squared_to(Vector2(h.x, h.y)) < h.z * h.z:
			return hazard_defs[i]
	return {}


## The landmark a hero touches now (not yet used), or an empty dictionary.
func spring_at(p: Vector2) -> bool:
	for s in springs:
		if p.distance_squared_to(Vector2(s.x, s.y)) < s.z * s.z:
			return true
	return false


## Fire bowls flicker; a few lights, so a cheap per-frame sine is fine.
func _process(dt: float) -> void:
	_t += dt
	for i in _flames.size():
		_flames[i].energy = 1.5 + 0.25 * sin(_t * 9.0 + i * 1.7) + 0.08 * sin(_t * 23.0 + i)


func landmark_at(p: Vector2) -> Dictionary:
	for l in landmarks:
		if not l["used"] and p.distance_squared_to(l["pos"]) < LANDMARK_TOUCH * LANDMARK_TOUCH:
			return l
	return {}


func use_landmark(l: Dictionary) -> void:
	l["used"] = true
	if l["node"] != null:
		(l["node"] as CanvasItem).modulate = Color(0.45, 0.45, 0.5)


func _free_point(rng: RandomNumberGenerator, margin: float) -> Vector2:
	for attempt in 40:
		var p := Vector2(rng.randf_range(-HALF + 60.0, HALF - 60.0), rng.randf_range(-HALF + 60.0, HALF - 60.0))
		if p.length() < CLEAR + margin:
			continue
		var ok := true
		for l in landmarks:
			ok = ok and p.distance_to(l["pos"]) > 90.0 + margin
		if ok:
			return p
	return Vector2(HALF * 0.5, HALF * 0.5)


func _add_obstacle(kind: String, p: Vector2) -> void:
	var r: float = GameData.OBSTACLE_RADIUS[kind]
	if p.length() < CLEAR or absf(p.x) > HALF - r or absf(p.y) > HALF - r:
		return
	for l in landmarks:
		if p.distance_to(l["pos"]) < 50.0:
			return
	for o in obstacles:
		if p.distance_to(Vector2(o.x, o.y)) < o.z + r + 4.0:
			return
	var i := obstacles.size()
	obstacles.append(Vector3(p.x, p.y, r))
	var reach := r + PAD
	for cx in range(floori((p.x - reach) / CELL), floori((p.x + reach) / CELL) + 1):
		for cy in range(floori((p.y - reach) / CELL), floori((p.y + reach) / CELL) + 1):
			var key := _key_xy(cx, cy)
			var list: PackedInt32Array = _cells.get(key, PackedInt32Array())
			list.append(i)
			_cells[key] = list
	var s := Sprite2D.new()
	s.texture = load("res://art/%s.png" % kind)
	s.scale = Vector2.ONE * GameData.ART_SCALE
	s.position = p
	s.offset.y = -s.texture.get_height() * 0.3  # base sits on the collision circle
	add_child(s)
	if kind == "brazier":
		var f := _light(Vector2(0, s.offset.y - 12.0), 3.5 / GameData.ART_SCALE, Color(1.0, 0.6, 0.3), 1.0)  # offset is in texture pixels
		s.add_child(f)
		_flames.append(f)


func _key(p: Vector2) -> int:
	return _key_xy(floori(p.x / CELL), floori(p.y / CELL))


static func _key_xy(cx: int, cy: int) -> int:
	return (cx + 1024) * 4096 + (cy + 1024)


func _build_visuals(edge_kind: String) -> void:
	for hi in hazards.size():
		var h := hazards[hi]
		var hazard := hazard_defs[hi]
		var c := Vector2(h.x, h.y)
		var poly := Polygon2D.new()
		var pts := PackedVector2Array()
		for k in 20:
			var a := k * TAU / 20.0
			pts.append(c + Vector2.from_angle(a) * h.z * (0.85 + 0.15 * sin(a * 3.0 + c.x)))
		poly.polygon = pts
		poly.color = hazard["color"]
		poly.z_index = -9
		add_child(poly)
		if hazard["dps"] > 0.0:
			add_child(_light(c, h.z / 40.0, Color(hazard["color"], 1.0), 0.6))
	for sp in springs:
		var c := Vector2(sp.x, sp.y)
		for ring: Array in [[1.18, Color(0.32, 0.3, 0.34, 1.0)], [1.0, Color(0.2, 0.6, 0.62, 0.9)], [0.6, Color(0.5, 1.0, 0.9, 0.6)]]:
			var pool := Polygon2D.new()  # stone rim, water, bright centre
			var pts := PackedVector2Array()
			for k in 16:
				var a := k * TAU / 16.0
				pts.append(c + Vector2.from_angle(a) * sp.z * float(ring[0]) * Vector2(1.0, 0.75) * (1.0 + 0.06 * sin(a * 5.0 + c.y)))
			pool.polygon = pts
			pool.color = ring[1]
			pool.z_index = -9
			add_child(pool)
		var label := Label.new()
		label.text = "Heilquelle"
		label.add_theme_font_size_override("font_size", 8)
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.size = Vector2(120, 12)
		label.position = c + Vector2(-60, -sp.z - 18)
		add_child(label)
		add_child(_light(c, 1.2, Color(0.4, 1.0, 0.85), 0.8))
	for l in landmarks:
		var def: Dictionary = GameData.LANDMARKS[l["kind"]]
		var s := Sprite2D.new()
		s.texture = load(def["tex"])
		s.scale = Vector2.ONE * GameData.ART_SCALE
		s.position = l["pos"]
		s.z_index = -5
		s.add_child(_light(Vector2.ZERO, 2.4 / GameData.ART_SCALE, def["light"], 1.0))
		var label := Label.new()
		label.text = def["name"]
		label.add_theme_font_size_override("font_size", 16)
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.size = Vector2(240, 20)
		label.position = Vector2(-120, -s.texture.get_height() * 0.5 - 26)
		s.add_child(label)
		add_child(s)
		l["node"] = s
	var edge := load("res://art/%s.png" % edge_kind) as Texture2D
	for k in int(HALF * 2.0 / 28.0) + 1:  # visual edge: the realm's stones along the bounds
		var t := -HALF + k * 28.0
		for p: Vector2 in [Vector2(t, -HALF - 6), Vector2(t, HALF + 6), Vector2(-HALF - 6, t), Vector2(HALF + 6, t)]:
			var s := Sprite2D.new()
			s.texture = edge
			s.scale = Vector2.ONE * GameData.ART_SCALE
			s.position = p
			s.modulate = Color(0.7, 0.7, 0.75)
			add_child(s)


func _light(at: Vector2, scale_f: float, color: Color, energy: float) -> PointLight2D:
	if _glow_tex == null:
		var g := Gradient.new()
		g.set_color(0, Color(1, 1, 1, 1))
		g.set_color(1, Color(1, 1, 1, 0))
		_glow_tex = GradientTexture2D.new()
		_glow_tex.gradient = g
		_glow_tex.fill = GradientTexture2D.FILL_RADIAL
		_glow_tex.fill_from = Vector2(0.5, 0.5)
		_glow_tex.fill_to = Vector2(1.0, 0.5)
	var light := PointLight2D.new()
	light.texture = _glow_tex
	light.texture_scale = scale_f
	light.energy = energy
	light.color = color
	light.position = at
	return light
