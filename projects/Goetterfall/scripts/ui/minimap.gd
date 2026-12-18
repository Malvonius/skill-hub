class_name Minimap
extends Control
## Tab: realm map with heroes, springs, landmarks, shrines and chests. Always: an arrow at the
## screen edge toward the god while it is off screen.

const SIZE := 150.0
const MARGIN := 8.0
const SPOT_COLORS := {"shrine": Color(1.0, 0.35, 0.3), "chest": Color(0.75, 0.45, 1.0), "choice": Color(1.0, 0.8, 0.3), "truhe": Color(1.0, 0.75, 0.4)}
const BOSS := Color(1.0, 0.2, 0.15)

var arena: Arena
var shown := false
var _t := 0.0


func _init(a: Arena) -> void:
	arena = a
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func _process(dt: float) -> void:
	_t += dt
	queue_redraw()


func _draw() -> void:
	var boss_at: Variant = _boss_pos()
	if shown:
		_draw_map(boss_at)
	if boss_at != null:
		_draw_boss_arrow(boss_at)


func _boss_pos() -> Variant:
	if arena.coop != null and not arena.coop.is_host:
		return arena.coop.boss_at
	if not arena.boss.active:
		return null
	var i := arena.boss._find()
	return arena.horde.pos[i] if i >= 0 else null


## Arrow on the screen edge toward the god, pulsing; hidden while the god is on screen.
func _draw_boss_arrow(at: Vector2) -> void:
	var cam := arena.get_viewport().get_camera_2d()
	if cam == null:
		return
	var view := get_viewport_rect().size
	var rel := (at - cam.get_screen_center_position()) * cam.zoom
	var half := view * 0.5 - Vector2(18, 18)
	if absf(rel.x) < half.x and absf(rel.y) < half.y:
		return
	var s := minf(half.x / maxf(absf(rel.x), 0.01), half.y / maxf(absf(rel.y), 0.01))
	var tip := view * 0.5 + rel * s
	var dir := rel.normalized()
	var side := dir.orthogonal() * 10.0
	var c := BOSS
	c.a = 0.65 + 0.35 * sin(_t * 6.0)
	draw_colored_polygon(PackedVector2Array([tip, tip - dir * 20.0 + side, tip - dir * 20.0 - side]), c)
	draw_string(get_theme_default_font(), tip - dir * 34.0 - Vector2(14, -4), "GOTT", HORIZONTAL_ALIGNMENT_LEFT, -1, 10, c)


func _draw_map(boss_at: Variant) -> void:
	var view := get_viewport_rect().size
	var box := Rect2(Vector2(view.x - SIZE - MARGIN, MARGIN + 24.0), Vector2(SIZE, SIZE))
	draw_rect(box, Color(0.05, 0.04, 0.08, 0.82))
	draw_rect(box, Color(0.85, 0.7, 0.35), false, 1.0)
	var map := arena.map
	for s in map.springs:
		draw_circle(_to_map(box, Vector2(s.x, s.y)), 2.5, Color(0.3, 0.9, 1.0))
	for l in map.landmarks:
		draw_rect(Rect2(_to_map(box, l["pos"]) - Vector2(2.5, 2.5), Vector2(5, 5)), Color(0.5, 0.5, 0.5) if l["used"] else Color(1.0, 0.9, 0.5))
	for spot: Dictionary in arena.gamble._spots:
		if SPOT_COLORS.has(spot["kind"]):  # secret chambers stay secret
			draw_circle(_to_map(box, spot["pos"]), 2.0, SPOT_COLORS[spot["kind"]])
	if boss_at != null:
		draw_circle(_to_map(box, boss_at), 4.0, BOSS)
	for i in arena.players.size():
		var p := arena.players[i]
		if not p.is_dead():
			draw_circle(_to_map(box, p.position), 3.0 if i == arena.local_slot else 2.5, Color.WHITE if i == arena.local_slot else Color(0.4, 1.0, 0.6))
	draw_string(get_theme_default_font(), box.position + Vector2(4, SIZE - 4), "Tab: Karte", HORIZONTAL_ALIGNMENT_LEFT, -1, 8, Color(0.8, 0.8, 0.8))


func _to_map(box: Rect2, p: Vector2) -> Vector2:
	return box.position + (p / (StageMap.HALF * 2.0) + Vector2(0.5, 0.5)) * SIZE
