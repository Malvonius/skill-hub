class_name Fortune
## Pure odds for the three gambling systems (no nodes, so tests can run them thousands of times).

enum Sym { RUNE, EYE, SKULL, COIN }
const SYM_TEXT := ["RUNE", "AUGE", "SCHÄDEL", "MÜNZE"]
const SYM_WEIGHT := [40.0, 22.0, 22.0, 16.0]

enum Slot { NOTHING, BLESSING, JACKPOT, CURSE, REFUND, DOUBLE }

## Shrine price options: [label, hp fraction, gold].
const SHRINE_PRICES := [["Opfere 25 % Leben", 0.25, 0], ["Opfere 30 Gold", 0.0, 30]]

## Chest roulette: item counts with weights; -1 = curse. Doubling the stake doubles items and curse odds.
const CHEST_ITEMS := [1, 3, 5, -1]
const CHEST_WEIGHT := [45.0, 15.0, 3.0, 37.0]  # 1, 3, 5 gifts or a curse

## Norn bets: id, text, seconds, goal (meaning depends on id).
const BETS := [
	{"id": "untouched", "text": "Überlebe %d s ohne Treffer", "time": 40.0, "goal": 0},
	{"id": "reaper", "text": "Ernte %d Seelen in 60 s", "time": 60.0, "goal": 0},
]
const CURSE_TIME := 60.0
const CURSE_SPAWN := 1.8
const CURSE_HP := 1.5
const CURSE_WEAK := 0.7  # hero damage while "schwaeche" holds
const CURSE_BLEED := 1.5  # hp lost per second while "blut" holds (never below 1)
## Each curse hits a different part of the run; one is drawn at random.
const CURSES := [
	{"id": "scharen", "name": "Fluch der Scharen", "text": "Die Toten erwachen in Scharen."},
	{"id": "eisen", "name": "Fluch des Eisens", "text": "Die Toten werden zäh."},
	{"id": "schwaeche", "name": "Fluch der Schwäche", "text": "Deine Waffen werden stumpf."},
	{"id": "gier", "name": "Fluch der Gier", "text": "Gold zerfällt zu Staub."},
	{"id": "blut", "name": "Fluch des Blutes", "text": "Dein Leben rinnt dahin."},
]


static func _weighted(rng: RandomNumberGenerator, weights: Array) -> int:
	var total := 0.0
	for w: float in weights:
		total += w
	var r := rng.randf() * total
	for i in weights.size():
		r -= float(weights[i])
		if r < 0.0:
			return i
	return weights.size() - 1


static func spin(rng: RandomNumberGenerator) -> Array[int]:
	var out: Array[int] = []
	for k in 3:
		out.append(_weighted(rng, SYM_WEIGHT))
	return out


## Three eyes = jackpot; two skulls = curse; two eyes = double blessing; three coins = refund;
## any other pair = blessing.
static func judge(reels: Array[int]) -> Slot:
	var counts := [0, 0, 0, 0]
	for s in reels:
		counts[s] += 1
	if counts[Sym.EYE] == 3:
		return Slot.JACKPOT
	if counts[Sym.SKULL] >= 2:
		return Slot.CURSE
	if counts[Sym.EYE] == 2:
		return Slot.DOUBLE
	if counts[Sym.COIN] == 3:
		return Slot.REFUND
	if counts.max() >= 2:
		return Slot.BLESSING
	return Slot.NOTHING


static func chest(rng: RandomNumberGenerator, doubled: bool) -> int:
	var w := CHEST_WEIGHT.duplicate()
	if doubled:
		w[3] *= 2.0
	var items: int = CHEST_ITEMS[_weighted(rng, w)]
	return items * 2 if doubled and items > 0 else items


## A bet for this moment of the run; the reaper goal scales with the current kill pace.
static func make_bet(rng: RandomNumberGenerator, kills_per_min: float) -> Dictionary:
	var bet: Dictionary = BETS[rng.randi_range(0, BETS.size() - 1)].duplicate()
	if bet["id"] == "reaper":
		bet["goal"] = maxi(30, int(kills_per_min * 1.3))
		bet["text"] = bet["text"] % bet["goal"]
	else:
		bet["text"] = bet["text"] % int(bet["time"])
	return bet
