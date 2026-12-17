class_name Critters
extends Node2D
## Harmless realm animals around the camera: they wander, flee from heroes, and come back
## when left far behind. Local only, like the weather: nothing here touches the game state.

const COUNT := 10
const REACH := 420.0  # farther from the view centre: respawn on its edge
const SCARE := 70.0
const WALK := 12.0
const RUN := 110.0

var _sprites: Array[Sprite2D] = []
var _vel := PackedVector2Array()
var _turn := PackedFloat32Array()
var _rng := RandomNumberGenerator.new()


func setup(tex: Texture2D, center: Vector2) -> void:
	for s in _sprites:
		s.queue_free()
	_sprites.clear()
	_vel.resize(COUNT)
	_turn.resize(COUNT)
	for i in COUNT:
		var s := Sprite2D.new()
		s.texture = tex
		s.z_index = -4  # full art size: small animals read better a bit big
		add_child(s)
		_sprites.append(s)
		_place(i, center, _rng.randf_range(80.0, REACH * 0.8))


func _place(i: int, center: Vector2, dist: float) -> void:
	_sprites[i].position = center + Vector2.from_angle(_rng.randf() * TAU) * dist
	_vel[i] = Vector2.ZERO
	_turn[i] = 0.0


## heroes: positions that scare; map: keeps animals out of rocks (may be null in tests).
func step(dt: float, center: Vector2, heroes: PackedVector2Array, map: StageMap) -> void:
	for i in _sprites.size():
		var s := _sprites[i]
		var p := s.position
		if p.distance_squared_to(center) > REACH * REACH:
			_place(i, center, REACH * 0.9)
			continue
		var flee := Vector2.ZERO
		for h in heroes:
			var off := p - h
			if off.length_squared() < SCARE * SCARE:
				flee += off.normalized()
		_turn[i] -= dt
		if flee != Vector2.ZERO:
			_vel[i] = flee.normalized() * RUN
		elif _turn[i] <= 0.0:
			_turn[i] = _rng.randf_range(1.0, 3.0)
			_vel[i] = Vector2.ZERO if _rng.randf() < 0.4 else Vector2.from_angle(_rng.randf() * TAU) * WALK
		p += _vel[i] * dt
		s.position = p if map == null else map.resolve(p, 3.0)
		if _vel[i].x != 0.0:
			s.flip_h = _vel[i].x < 0.0
		s.offset.y = -absf(sin(Time.get_ticks_msec() * 0.02 + i)) * 2.0 if _vel[i].length_squared() > WALK * WALK * 4.0 else 0.0  # hop while running
