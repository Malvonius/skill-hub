class_name Gamble
extends Node
## The three gambling systems in a run: sacrifice shrines (slots), cursed chests (roulette, double
## or nothing) and Norn bets (a condition for the next minute). Owns gold and the curse timer.

const TOUCH := 12.0
const REARM := 28.0  # walk this far away before a declined shrine asks again
const BET_FIRST := 150.0
const BET_EVERY := 240.0
const BET_GOLD := 40
const BET_GIFTS := 3
const REFUND_GOLD := 60
const SPOT_KINDS: Array[String] = ["shrine", "chest", "choice", "secret", "truhe"]  # index = co-op wire code
const MERCHANT_HEAL := 40
const MERCHANT_GIFT := 80
const SPIN_FRAMES := 10
const SPIN_FRAME_TIME := 0.08

var golds := PackedInt32Array([0])  # per hero
var gold: int:  # the actor's purse
	get:
		return golds[actor]
	set(v):
		golds[actor] = v
var curse_t := 0.0
var curse_kind := ""  # id from Fortune.CURSES while curse_t > 0
var busy := false
var auto_answer := 0  # autopilot's pick in dialogs (tests)
var bet := {}
var bet_t := 0.0
var arena: Arena
var actor := 0  # hero slot at the shrine or chest (co-op); bets belong to the whole party
var status := ""  # last status line, sent to co-op clients
var _bet_kills0 := 0
var _bet_hits0 := 0
var _next_bet := BET_FIRST
var _spots: Array[Dictionary] = []  # {kind, pos, node, key, armed}
var _used := {}  # chunk keys of spent shrines, so they stay spent when the chunk reloads
var _flash := ""
var _flash_t := 0.0


func setup(a: Arena) -> void:
	arena = a


func _curse(id: String) -> bool:
	return curse_t > 0.0 and curse_kind == id


func spawn_mult() -> float:
	return Fortune.CURSE_SPAWN if _curse("scharen") else 1.0


func hp_mult() -> float:
	return Fortune.CURSE_HP if _curse("eisen") else 1.0


func gold_mult() -> int:
	return 0 if _curse("gier") else 1


func is_used(key: int) -> bool:
	return _used.has(key)


func add_spot(kind: String, at: Vector2, node: Node2D, key: int = -1) -> void:
	_spots.append({"kind": kind, "pos": at, "node": node, "key": key, "armed": true})


## Called when the arena unloads a world chunk: forget its shrines (the node is freed by the arena).
func remove_chunk(key: int) -> void:
	_spots = _spots.filter(func(s: Dictionary) -> bool: return s["key"] != key)


func spot_count(kind: String) -> int:
	return _spots.filter(func(s: Dictionary) -> bool: return s["kind"] == kind).size()


func step(dt: float) -> void:
	curse_t = maxf(0.0, curse_t - dt)
	var weak := Fortune.CURSE_WEAK if _curse("schwaeche") else 1.0
	for a in arena.arsenals:
		a.curse_mult = weak
	if _curse("blut"):
		for p in arena.players:
			if p.hp > 1.0:
				p.hp = maxf(1.0, p.hp - Fortune.CURSE_BLEED * dt)
	_flash_t = maxf(0.0, _flash_t - dt)
	_step_bet(dt)
	if not busy:
		_check_spots()
		if arena.time >= _next_bet and bet.is_empty() and not arena.boss.active:
			_next_bet = arena.time + BET_EVERY
			offer_bet()
	_refresh_status()


func _check_spots() -> void:
	for spot in _spots:
		var d2 := INF
		var who := 0
		for i in arena.players.size():
			var p := arena.players[i]
			var d: float = p.position.distance_squared_to(spot["pos"])
			if d < d2 and not p.is_dead():
				d2 = d
				who = i
		if not spot["armed"]:
			spot["armed"] = d2 > REARM * REARM
		elif d2 < TOUCH * TOUCH:
			actor = who
			if spot["kind"] == "shrine":
				open_shrine(spot)
			elif spot["kind"] == "choice":
				open_choice(spot)
			elif spot["kind"] == "truhe":
				_consume(spot)
				open_plain_chest()
				return
			elif spot["kind"] == "secret":
				_consume(spot)
				arena.reveal_secret(spot["pos"])
				return
			else:
				open_chest(spot)
			return


## Weapon altar: one of two weapons (new or a level up), free, once.
func open_choice(spot: Dictionary) -> void:
	var arsenal := arena.arsenals[actor]
	var picks: Array[String] = []
	for id in arsenal.roll_offers(12):
		if GameData.is_weapon(id) and picks.size() < 2:
			picks.append(id)
	if picks.is_empty():
		spot["armed"] = false
		return
	_pause(true)
	var opts: Array[String] = []
	for id in picks:
		var lv := arsenal.level_of(id)
		opts.append("%s – %s" % [GameData.display_name(id), "neu" if lv == 0 else "Stufe %d" % (lv + 1)])
	opts.append("Weitergehen")
	var i: int = await _ask("Altar der Wahl", "Die Götter bieten zwei Waffen. Nimm eine.", opts)
	if i < picks.size():
		arsenal.apply(picks[i])
		_consume(spot)
		arena.sound.play("levelup", 0.0)
	else:
		spot["armed"] = false
	_pause(false)


## Charon's market between realms: gold for healing or gifts, until the hero walks on.
func open_merchant(slot: int, gods: int) -> void:
	actor = slot
	var heal_cost := MERCHANT_HEAL + 15 * gods
	var gift_cost := MERCHANT_GIFT + 30 * gods
	var player := arena.players[slot]
	_pause(true)
	while true:
		var opts: Array[String] = ["Heilung (voll) – %d Gold" % heal_cost, "Gabe – %d Gold" % gift_cost, "Weiterziehen"]
		var body := "Charon, der Fährmann, wartet am Ufer.\nDein Gold: %d" % gold
		var i: int = await _ask("Händler zwischen den Reichen", body, opts)
		var cost := heal_cost if i == 0 else gift_cost
		if i > 1 or gold < cost or (i == 0 and player.hp >= player.max_hp):
			break
		gold -= cost
		if i == 0:
			player.hp = player.max_hp
		else:
			_say("Gabe: " + ", ".join(gift(1)))
		arena.sound.play("levelup", 0.0)
		_refresh_status()
	_pause(false)


## The world forge between realms: one damage upgrade per crossing, free.
func open_forge(slot: int, realm_name: String) -> void:
	actor = slot
	var arsenal := arena.arsenals[slot]
	var picks := arsenal.forge_offers(3)
	if picks.is_empty():
		return
	_pause(true)
	var opts: Array[String] = []
	for id in picks:
		var def: Dictionary = GameData.FORGE[id]
		opts.append("%s – %s (Stufe %d)" % [def["name"], def["desc"], int(arsenal.forge.get(id, 0)) + 1])
	var i: int = await _ask("Schmiede der Welten", "%s ist härter. Die Zwerge schmieden dir eine Gabe." % realm_name, opts)
	arsenal.apply_forge(picks[clampi(i, 0, picks.size() - 1)])
	arena.sound.play("levelup", 0.0)
	_pause(false)


## Spots for co-op clients: [kind (index in SPOT_KINDS), x, y] each.
func spot_data() -> PackedFloat32Array:
	var out := PackedFloat32Array()
	for spot in _spots:
		var at: Vector2 = spot["pos"]
		out.append_array([float(SPOT_KINDS.find(spot["kind"])), at.x, at.y])
	return out


func _consume(spot: Dictionary) -> void:
	_spots.erase(spot)
	if spot["key"] >= 0:
		_used[spot["key"]] = true
	var node: Node2D = spot["node"]
	if is_instance_valid(node):
		node.queue_free()


func _ask(title: String, body: String, options: Array[String]) -> int:
	if arena.autopilot and arena.coop == null:
		return auto_answer
	if arena.coop != null:
		return await arena.coop.ask(actor, title, body, options)
	arena.hud.show_prompt(title, body, options)
	var i: int = await arena.hud.answered
	return i


func _frame(title: String, body: String) -> void:
	arena.sound.play("tick")
	if arena.autopilot and arena.coop == null:
		return
	if arena.coop != null:
		arena.coop.show_all(title, body)
	else:
		arena.hud.show_prompt(title, body, [])
	await arena.get_tree().create_timer(SPIN_FRAME_TIME, true).timeout


func _pause(on: bool) -> void:
	busy = on
	arena.set_paused(on)
	if not on:
		arena.hud.hide_prompt()
		if arena.coop != null:
			arena.coop.event_all("hide_prompt", [])
		arena.grant_levelups(0)


func open_shrine(spot: Dictionary) -> void:
	_pause(true)
	var opts: Array[String] = []
	for price in Fortune.SHRINE_PRICES:
		opts.append(price[0] + ("" if gold >= int(price[2]) else " (zu wenig Gold)"))
	opts.append("Weitergehen")
	var title := "Opferschrein"
	var i: int = await _ask(title, "Drei Walzen. Augen bringen Segen,\nzwei Schädel einen Fluch.", opts)
	if i >= Fortune.SHRINE_PRICES.size() or gold < int(Fortune.SHRINE_PRICES[i][2]):
		spot["armed"] = false
		_pause(false)
		return
	var price: Array = Fortune.SHRINE_PRICES[i]
	gold -= int(price[2])
	var player := arena.players[actor]
	player.hp = maxf(1.0, player.hp - player.max_hp * float(price[1]))
	_consume(spot)
	_refresh_status()
	for f in SPIN_FRAMES:
		await _frame(title, _reel_text([arena.rng.randi_range(0, 3), arena.rng.randi_range(0, 3), arena.rng.randi_range(0, 3)]))
	var reels := Fortune.spin(arena.rng)
	var levels := 0
	var result := ""
	match Fortune.judge(reels):
		Fortune.Slot.JACKPOT:
			levels = 3
			result = "JACKPOT! Drei Gaben der Götter."
		Fortune.Slot.DOUBLE:
			levels = 2
			result = "Zwei Augen: zwei Gaben."
		Fortune.Slot.BLESSING:
			levels = 1
			result = "Segen: eine Gabe."
		Fortune.Slot.CURSE:
			result = "FLUCH! " + _cursed()
		Fortune.Slot.REFUND:
			gold += REFUND_GOLD
			player.heal(30.0)
			result = "Der Fährmann zahlt: +%d Gold." % REFUND_GOLD
		_:
			result = "Nichts. Die Götter schweigen."
	await _ask(title, _reel_text(reels) + "\n" + result, ["Weiter"] as Array[String])
	_pause(false)
	if levels > 0:
		arena.sound.play("win", 0.0)
		arena.grant_levelups(levels, actor)


func open_chest(spot: Dictionary) -> void:
	_pause(true)
	var title := "Verfluchte Truhe"
	var i: int = await _ask(title, "1, 3 oder 5 Gaben – oder ein Fluch.", ["Öffnen", "Einsatz verdoppeln (x2 Gaben, x2 Fluch)"] as Array[String])
	var doubled := i == 1
	_consume(spot)
	var faces := ["1", "3", "5", "FLUCH"]
	for f in SPIN_FRAMES:
		await _frame(title, "»  %s  «" % faces[f % faces.size()])
	var n := Fortune.chest(arena.rng, doubled)
	var result := ""
	if n < 0:
		result = "Die Truhe beißt zurück!\n" + _cursed()
	else:
		var arsenal := arena.arsenals[actor]
		if arsenal.blessings.has("midas"):
			n += 1
		arena.sound.play("win", 0.0)
		result = "%d Gaben:\n%s" % [n, ", ".join(gift(n))]
		var evo := arsenal.ready_evolution()
		if evo != "":
			arsenal.evolve(evo)
			var def: Dictionary = GameData.EVOLUTIONS[evo]
			result = "GÖTTLICHE FORM: %s!\n%s\n\n%s" % [def["name"], def["desc"], result]
	await _ask(title, result, ["Weiter"] as Array[String])
	_pause(false)


## Plain chest: one gift, no risk (cursed chests pay more but may bite).
func open_plain_chest() -> void:
	arena.sound.play("coin", 0.0)
	_say("Truhe: " + ", ".join(gift(1)))


## Applies n random upgrades at once to the actor's build (chests, won bets). Returns their names.
func gift(n: int) -> PackedStringArray:
	var names := PackedStringArray()
	var arsenal := arena.arsenals[actor]
	for k in n:
		var id: String = arsenal.roll_offers(1)[0]
		arsenal.apply(id)
		names.append(GameData.display_name(id))
	return names


func offer_bet() -> void:
	actor = 0  # the host speaks for the party
	_pause(true)
	var minutes := maxf(arena.time / 60.0, 1.0)
	var b := Fortune.make_bet(arena.rng, arena.kills / minutes)
	var body := "%s\nGewinn: %d Gaben + %d Gold. Verlust: Fluch." % [b["text"], BET_GIFTS, BET_GOLD]
	var i: int = await _ask("Die Nornen wetten", body, ["Annehmen", "Ablehnen"] as Array[String])
	if i == 0:
		bet = b
		bet_t = float(b["time"])
		_bet_kills0 = arena.kills
		_bet_hits0 = _hits()
	_pause(false)


func _step_bet(dt: float) -> void:
	if bet.is_empty():
		return
	bet_t -= dt
	var won := false
	var lost := false
	if bet["id"] == "untouched":
		lost = _hits() > _bet_hits0
		won = not lost and bet_t <= 0.0
	else:
		won = arena.kills - _bet_kills0 >= int(bet["goal"])
		lost = not won and bet_t <= 0.0
	if won:
		arena.sound.play("win", 0.0)
		for i in arena.players.size():  # a won bet pays every hero
			actor = i
			gold += BET_GOLD
			gift(BET_GIFTS)
		_say("Wette gewonnen! +%d Gaben, +%d Gold" % [BET_GIFTS, BET_GOLD])
		bet = {}
	elif lost:
		_say("Wette verloren. " + _cursed().get_slice("\n", 0))
		bet = {}


## Draws a random curse and starts it; returns "name\ntext" for the reveal.
func _cursed() -> String:
	var c: Dictionary = Fortune.CURSES[arena.rng.randi_range(0, Fortune.CURSES.size() - 1)]
	curse_kind = c["id"]
	curse_t = _curse_time()
	arena.sound.play("curse", 0.0)
	return "%s\n%s" % [c["name"], c["text"]]


func _curse_time() -> float:
	var breaker := arena.arsenals.any(func(a: Arsenal) -> bool: return a.blessings.has("fluchbrecher"))
	return Fortune.CURSE_TIME * (0.5 if breaker else 1.0)


func _hits() -> int:
	var total := 0
	for p in arena.players:
		total += p.hits_taken
	return total


func _say(text: String) -> void:
	_flash = text
	_flash_t = 3.0


func _reel_text(reels: Array) -> String:
	return "[ %s | %s | %s ]" % [Fortune.SYM_TEXT[reels[0]], Fortune.SYM_TEXT[reels[1]], Fortune.SYM_TEXT[reels[2]]]


func _refresh_status() -> void:
	var parts := PackedStringArray()
	if curse_t > 0.0:
		var cname := "Fluch"
		for c in Fortune.CURSES:
			if c["id"] == curse_kind:
				cname = c["name"]
		parts.append("%s %d s" % [cname, int(ceil(curse_t))])
	if not bet.is_empty():
		var progress := "" if bet["id"] == "untouched" else " %d/%d" % [arena.kills - _bet_kills0, int(bet["goal"])]
		parts.append("Wette%s %d s" % [progress, int(ceil(bet_t))])
	if _flash_t > 0.0:
		parts.append(_flash)
	status = "   ".join(parts)
	arena.hud.set_status(status_for(golds[arena.local_slot]))


## The status line with one hero's gold in front (co-op clients build theirs from the snapshot).
func status_for(purse: int) -> String:
	return "Gold %d" % purse + ("   " + status if status != "" else "")
