class_name Hub
extends Node2D
## Halle der Gefallenen: a small walkable room. Stations: rune altar (meta tree), memory stele,
## grave of the fallen hero, and the gate that starts a run after picking a hero.

const ROOM := Rect2(32, 40, 576, 288)  # walkable floor inside the walls
const TOUCH := 22.0
const DARKNESS := Color(0.22, 0.18, 0.3)

var options: OptionsMenu
var player: Player
var _stations: Array[Dictionary] = []  # {id, pos, label}
var _near := ""
var _ui: CanvasLayer
var _ash: Label
var _hint: Label
var _panel: PanelContainer
var _panel_box: VBoxContainer
var _scroll: ScrollContainer
const PANEL_MAX_H := 330.0
var _light_tex: GradientTexture2D
var _lobby := false  # the co-op lobby is the open panel
var _address := "127.0.0.1"
var _torches: Array[PointLight2D] = []
const TORCH_X: Array[float] = [100.0, 230.0, 410.0, 540.0]
const STONE := Color(0.15, 0.13, 0.18)
const MORTAR := Color(0.09, 0.08, 0.11)
const GOLD := Color(0.86, 0.66, 0.3)


func _ready() -> void:
	Save.load_game()
	var sound := Sound.new()
	add_child(sound)
	sound.music("hub")
	options = OptionsMenu.new()
	add_child(options)
	var dark := CanvasModulate.new()
	dark.color = DARKNESS
	add_child(dark)
	_light_tex = _gradient()
	var floor_tiles := Sprite2D.new()
	floor_tiles.texture = load("res://art/ground.png")
	floor_tiles.texture_repeat = CanvasItem.TEXTURE_REPEAT_ENABLED
	floor_tiles.region_enabled = true
	floor_tiles.region_rect = Rect2(Vector2.ZERO, ROOM.size / GameData.ART_SCALE)
	floor_tiles.scale = Vector2.ONE * GameData.ART_SCALE
	floor_tiles.centered = false
	floor_tiles.position = ROOM.position
	floor_tiles.z_index = -10
	add_child(floor_tiles)

	_build_hall()
	_station("runes", Vector2(110, 190), "res://art/runestone.png", "Runenaltar", Color(0.45, 0.65, 1.0))
	_station("powers", Vector2(110, 80), "res://art/altar.png", "Ahnenschrein", Color(1.0, 0.6, 0.3))
	_station("memories", Vector2(320, 80), "res://art/runestone.png", "Stele der Erinnerung", Color(0.9, 0.8, 0.5))
	_station("deeds", Vector2(530, 80), "res://art/column.png", "Halle der Taten", Color(1.0, 0.8, 0.4))
	if not Save.fallen.is_empty():
		_station("grave", Vector2(530, 190), "res://art/skull.png", "Grab des Gefallenen", Color(1.0, 0.4, 0.3))
	_station("gate", Vector2(320, 290), "res://art/gate.png", "Tor ins Nebelmoor", Color(0.7, 0.4, 1.0))

	player = Player.new()
	player.position = Vector2(320, 200)
	add_child(player)
	var hero := Save.next_character if GameData.CHARACTERS.has(Save.next_character) else "sigrun"
	player.def_id = hero
	player.setup(GameData.CHARACTERS[hero], {"skin": Save.hero_meta(hero)["skin"]})
	player.add_child(_light(Color(1.0, 0.86, 0.66), 1.6))
	var cam := Camera2D.new()
	cam.position = Vector2(320, 180)
	add_child(cam)
	_build_ui()
	var net := NetSession.get_net()
	if net != null:
		net.roster_changed.connect(_on_roster_changed)
		net.closed.connect(_on_net_closed)
		if net.active():  # back from a co-op run: the party stays together
			net.lobby_open()
			open_lobby()


func _build_hall() -> void:
	## Dungeon hall dressing: torches on the back wall and braziers flanking the gate (walls in _draw).
	for x in TORCH_X:
		var l := _light(Color(1.0, 0.62, 0.3), 0.75)
		l.position = Vector2(x, 22)
		add_child(l)
		_torches.append(l)
	for x in [276.0, 364.0]:
		var b := Sprite2D.new()
		b.texture = load("res://art/brazier.png")
		b.position = Vector2(x, 296)
		b.scale = Vector2.ONE * GameData.ART_SCALE
		b.add_child(_light(Color(1.0, 0.55, 0.25), 0.7 / b.scale.x))
		add_child(b)
	queue_redraw()


func _draw() -> void:
	var r := ROOM
	# back wall: staggered bricks, a darker plinth, torch brackets with flames
	draw_rect(Rect2(r.position.x - 16, 0, r.size.x + 32, r.position.y), MORTAR)
	for row in 5:
		var y := 2.0 + row * 7.6
		var off := 0.0 if row % 2 == 0 else 9.0
		var x := r.position.x - 16 - off
		while x < r.end.x + 16:
			var bx := maxf(x + 1, r.position.x - 16)
			var bw := minf(x + 17, r.end.x + 16) - bx
			if bw > 0:
				draw_rect(Rect2(bx, y, bw, 6.4), STONE.lightened(0.05 * ((int(x) / 18 + row) % 3)))
			x += 18.0
	draw_rect(Rect2(r.position.x - 16, r.position.y - 4, r.size.x + 32, 4), MORTAR.lightened(0.1))
	for x in TORCH_X:
		draw_rect(Rect2(x - 1.5, 20, 3, 9), Color(0.35, 0.24, 0.16))
		draw_rect(Rect2(x - 2.5, 18, 5, 2), Color(0.25, 0.25, 0.28))
		draw_circle(Vector2(x, 15), 2.6, Color(1.0, 0.55, 0.2))
		draw_circle(Vector2(x, 15.6), 1.4, Color(1.0, 0.9, 0.5))
	# side walls and front ledge
	for wx in [r.position.x - 16, r.end.x]:
		draw_rect(Rect2(wx, r.position.y - 4, 16, r.size.y + 20), MORTAR)
		for y in range(int(r.position.y), int(r.end.y), 12):
			draw_rect(Rect2(wx + 2, y + 1, 12, 10), STONE.darkened(0.25))
	draw_rect(Rect2(r.position.x - 16, r.end.y, r.size.x + 32, 16), MORTAR)
	# carpet from the hall's centre to the gate
	var c := Rect2(300, 118, 40, r.end.y - 118)
	draw_rect(c, GOLD.darkened(0.35))
	draw_rect(c.grow(-2), Color(0.26, 0.04, 0.06))
	for y in range(int(c.position.y) + 10, int(c.end.y) - 4, 22):
		draw_rect(Rect2(318, y, 4, 4), GOLD.darkened(0.15))


func _gradient() -> GradientTexture2D:
	var grad := Gradient.new()
	grad.set_color(0, Color(1, 1, 1, 1))
	grad.set_color(1, Color(1, 1, 1, 0))
	var tex := GradientTexture2D.new()
	tex.gradient = grad
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	tex.width = 256
	tex.height = 256
	return tex


func _light(color: Color, scale_f: float) -> PointLight2D:
	var l := PointLight2D.new()
	l.texture = _light_tex
	l.texture_scale = scale_f
	l.color = color
	return l


func _station(id: String, at: Vector2, tex: String, title: String, color: Color) -> void:
	var s := Sprite2D.new()
	s.texture = load(tex)
	s.position = at
	var size_f := 2.0 if s.texture.get_width() < 48 else 1.0  # small props read as altars at hub size
	s.scale = Vector2.ONE * GameData.ART_SCALE * size_f
	s.add_child(_light(color, 0.9 * size_f / s.scale.x))
	add_child(s)
	var label := Label.new()
	label.scale = Vector2.ONE / s.scale
	label.text = title
	label.add_theme_font_size_override("font_size", 9)
	label.add_theme_color_override("font_color", Color(1.0, 0.88, 0.62))
	var plaque := StyleBoxFlat.new()  # dark plate with a gold rim, dungeon-crawler style
	plaque.bg_color = Color(0.07, 0.05, 0.09, 0.88)
	plaque.border_color = GOLD
	plaque.set_border_width_all(1)
	plaque.set_content_margin_all(2)
	plaque.content_margin_left = 5
	plaque.content_margin_right = 5
	label.add_theme_stylebox_override("normal", plaque)
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	var mat := CanvasItemMaterial.new()
	mat.light_mode = CanvasItemMaterial.LIGHT_MODE_UNSHADED  # readable in the dark
	label.material = mat
	s.add_child(label)
	label.reset_size()  # plaque hugs the text; needs the theme, so after entering the tree
	label.position = Vector2(-label.size.x / 2, -36) / s.scale
	_stations.append({"id": id, "pos": at})


func _build_ui() -> void:
	_ui = CanvasLayer.new()
	add_child(_ui)
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.theme = Hud.make_theme()
	_ui.add_child(root)
	_ash = Label.new()
	_ash.position = Vector2(8, 6)
	_ash.add_theme_color_override("font_color", Color(1.0, 0.8, 0.45))
	root.add_child(_ash)
	_hint = Label.new()
	_hint.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_hint.position = Vector2(-160, -18)
	_hint.size = Vector2(320, 14)
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(_hint)
	_panel = PanelContainer.new()
	_panel.set_anchors_preset(Control.PRESET_CENTER)
	_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_panel.grow_vertical = Control.GROW_DIRECTION_BOTH
	_panel.visible = false
	root.add_child(_panel)
	_scroll = ScrollContainer.new()  # long lists (9+ heroes) scroll and follow keyboard focus
	_scroll.follow_focus = true
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_panel.add_child(_scroll)
	_panel_box = VBoxContainer.new()
	_scroll.add_child(_panel_box)
	_refresh()


func _refresh() -> void:
	_ash.text = "Götterasche: %d" % Save.ash


func _process(delta: float) -> void:
	var t := Time.get_ticks_msec() * 0.001
	for i in _torches.size():
		_torches[i].energy = 0.85 + 0.15 * sin(t * 7.3 + i * 1.9) + 0.08 * sin(t * 17.0 + i)
	if _panel.visible or options.is_open():
		return
	player.step(delta, PlayerInput.move_vector())
	player.position = player.position.clamp(ROOM.position, ROOM.end)
	_near = ""
	for s in _stations:
		if player.position.distance_to(s["pos"]) < TOUCH:
			_near = s["id"]
	_hint.text = ("%s / Start: Optionen" % PlayerInput.key_name("menu")) if _near == "" else ("%s / A: benutzen" % PlayerInput.key_name("use"))


func _unhandled_input(event: InputEvent) -> void:
	if options.is_open():
		return
	if _panel.visible:
		if event.is_action_pressed("menu") or event.is_action_pressed("ui_cancel"):
			close_panel()
	elif event.is_action_pressed("menu"):
		options.open(false)
	elif _near != "" and event.is_action_pressed("use"):
		use(_near)


func use(id: String) -> void:
	match id:
		"runes":
			open_runes()
		"powers":
			open_powers()
		"memories":
			var lines := PackedStringArray()
			for m in Save.memories:
				lines.append(GameData.MEMORIES[m])
			_open_text("Stele der Erinnerung", "\n\n".join(lines) if not lines.is_empty() else "Die Stele ist leer. Besiege einen gefallenen Gott.")
		"grave":
			var f := Save.fallen
			if f.is_empty():
				return
			_open_text("Grab des Gefallenen", "%s fiel bei %02d:%02d auf Stufe %d.\nIm nächsten Lauf erhebt sich der Schatten zur selben Zeit.\nBesiege ihn: seine erste Waffe und %d Asche gehören dir." % [
				GameData.CHARACTERS[f["character"]]["name"], int(f["time"]) / 60, int(f["time"]) % 60, int(f["level"]), int(f.get("ash", 0)) / 2])
		"gate":
			open_heroes()
		"deeds":
			open_deeds()


## Statistics over all runs and the achievement list (earned ones marked).
func open_deeds() -> void:
	var t := Save.totals()
	_clear_panel("Halle der Taten – %d/%d Erfolge" % [Save.achievements().size(), GameData.ACHIEVEMENTS.size()])
	var stats := Label.new()
	stats.text = "Läufe %d · Siege %d · Feinde %d\nGötter %d · Champions %d · Längster Lauf %02d:%02d" % [
		t["runs"], t["wins"], t["kills"], t["gods"], t["champs"], int(t["best"]) / 60, int(t["best"]) % 60]
	stats.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_panel_box.add_child(stats)
	var earned := Save.achievements()
	for a: Dictionary in GameData.ACHIEVEMENTS:
		var got := earned.has(a["name"])
		var l := Label.new()
		l.text = "%s %s – %s" % ["★" if got else "☆", a["name"], a["desc"]]
		l.modulate = Color(1.0, 0.85, 0.45) if got else Color(0.55, 0.55, 0.6)
		_panel_box.add_child(l)
	for id: String in Save.hero_stats:
		var hs: Dictionary = Save.hero_stats[id]
		var l := Label.new()
		l.text = "%s: %d Läufe, %d Siege, %d Feinde" % [GameData.CHARACTERS[id]["name"], int(hs.get("runs", 0)), int(hs.get("wins", 0)), int(hs.get("kills", 0))]
		_panel_box.add_child(l)
	_close_button()


func _clear_panel(title: String) -> void:
	for c in _panel_box.get_children():
		_panel_box.remove_child(c)  # detach now so child indices below are the new ones
		c.queue_free()
	var head := Label.new()
	head.text = title
	head.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	head.add_theme_color_override("font_color", Color(1.0, 0.75, 0.35))
	_panel_box.add_child(head)
	_panel.visible = true


func _close_button() -> void:
	var b := Button.new()
	b.text = "Schließen (Esc)"
	b.pressed.connect(close_panel)
	_panel_box.add_child(b)
	var size := _panel_box.get_combined_minimum_size()
	_scroll.custom_minimum_size = Vector2(size.x, minf(size.y, PANEL_MAX_H))
	_scroll.scroll_vertical = 0


func close_panel() -> void:
	_panel.visible = false
	_lobby = false


func _button(text: String, action: Callable) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(300, 0)
	b.pressed.connect(action)
	_panel_box.add_child(b)
	return b


func host_coop() -> void:
	if NetSession.get_net().host() != OK:
		_open_text("Koop", "Hosten fehlgeschlagen. Ist Port %d schon belegt?" % NetSession.PORT)
		return
	open_lobby()


func open_join() -> void:
	_clear_panel("Koop beitreten")
	var edit := LineEdit.new()
	edit.text = _address
	edit.placeholder_text = "IP-Adresse des Hosts"
	edit.custom_minimum_size = Vector2(300, 0)
	edit.text_submitted.connect(join_coop)
	_panel_box.add_child(edit)
	_button("Verbinden", func() -> void: join_coop(edit.text))
	_close_button()
	edit.grab_focus()


func join_coop(address: String) -> void:
	_address = address.strip_edges()
	if _address == "" or NetSession.get_net().join(_address) != OK:
		_open_text("Koop", "Adresse ungültig.")
		return
	open_lobby()


## Who is in the party, the hero choice and (host) the start button.
func open_lobby() -> void:
	var net := NetSession.get_net()
	_clear_panel("Koop-Lobby (%d/%d)" % [net.roster.size(), NetSession.MAX_PLAYERS])
	_lobby = true
	var lines := PackedStringArray()
	if net.is_host():
		lines.append("Deine Adresse: %s  ·  Port %d (UDP)" % [", ".join(_local_ips()), NetSession.PORT])
	var ids := net.ids()
	if ids.is_empty():
		lines.append("Verbinde …")
	for k in ids.size():
		var id: int = ids[k]
		var hero := str(net.roster[id]["hero"])
		lines.append("P%d  %s%s" % [k + 1, GameData.CHARACTERS[hero]["name"], "  (du)" if id == multiplayer.get_unique_id() else ""])
	if not net.is_host() and not ids.is_empty():
		lines.append("Warte auf den Host …")
	var info := Label.new()
	info.text = "\n".join(lines)
	_panel_box.add_child(info)
	if net.is_host():
		_button("Lauf starten", net.start_run)
	for id in GameData.CHARACTER_ORDER:
		if GameData.hero_lock(id, Save.memories) == "":
			var c: Dictionary = GameData.CHARACTERS[id]
			var b := _button("Held: %s – %s" % [c["name"], GameData.display_name(c["weapon"])], func() -> void: net.set_hero(id))
			b.icon = load(c["tex"])
			b.add_theme_constant_override("icon_max_width", 16)
			b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_button("Lobby verlassen", leave_coop)
	_close_button()
	(_panel_box.get_child(2) as Button).grab_focus()


func leave_coop() -> void:
	NetSession.get_net().leave()
	close_panel()


func _on_roster_changed() -> void:
	if _lobby and _panel.visible:
		open_lobby()


func _on_net_closed(reason: String) -> void:
	_lobby = false
	_open_text("Koop", reason)


static func _local_ips() -> PackedStringArray:
	var out := PackedStringArray()
	for a in IP.get_local_addresses():
		if a.count(".") == 3 and not a.begins_with("127.") and not a.begins_with("169.254."):
			out.append(a)
	return out if not out.is_empty() else PackedStringArray(["127.0.0.1"])


func _open_text(title: String, body: String) -> void:
	_clear_panel(title)
	var l := Label.new()
	l.text = body
	l.autowrap_mode = TextServer.AUTOWRAP_WORD
	l.custom_minimum_size = Vector2(360, 0)
	_panel_box.add_child(l)
	_close_button()


func open_runes() -> void:
	_clear_panel("Runenbaum – Götterasche: %d" % Save.ash)
	var cols := HBoxContainer.new()
	_panel_box.add_child(cols)
	for branch in GameData.RUNE_BRANCHES.size():
		var col := VBoxContainer.new()
		var name_label := Label.new()
		name_label.text = GameData.RUNE_BRANCHES[branch]
		name_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		col.add_child(name_label)
		for id: String in GameData.RUNES:
			var r: Dictionary = GameData.RUNES[id]
			if int(r["branch"]) != branch:
				continue
			var b := Button.new()
			b.custom_minimum_size = Vector2(150, 40)
			var state := "GEKAUFT" if Save.runes.has(id) else ("%d Asche" % int(r["cost"]) if Save.can_buy(id) else "gesperrt (%d)" % int(r["cost"]))
			b.text = "%s\n%s · %s" % [r["name"], r["desc"], state]
			b.disabled = not Save.can_buy(id)
			b.pressed.connect(func() -> void:
				Save.buy(id)
				_refresh()
				open_runes())
			col.add_child(b)
		cols.add_child(col)
	_close_button()


func open_powers() -> void:
	_clear_panel("Ahnenschrein – Götterasche: %d" % Save.ash)
	var grid := GridContainer.new()
	grid.columns = 3
	_panel_box.add_child(grid)
	for id: String in GameData.POWERS:
		var def: Dictionary = GameData.POWERS[id]
		var rank := int(Save.powers.get(id, 0))
		var price := Save.power_price(id)
		var b := Button.new()
		b.custom_minimum_size = Vector2(150, 40)
		var pips := "■".repeat(rank) + "□".repeat(int(def["max"]) - rank)
		b.text = "%s %s\n%s · %s" % [def["name"], pips, def["desc"], "VOLL" if price < 0 else "%d Asche" % price]
		b.disabled = price < 0 or Save.ash < price
		b.pressed.connect(func() -> void:
			Save.buy_power(id)
			_refresh()
			open_powers())
		grid.add_child(b)
	if Save.power_spent > 0:
		_button("Alles zurückerstatten (+%d Asche)" % Save.power_spent, func() -> void:
			Save.refund_powers()
			_refresh()
			open_powers())
	_close_button()


func open_heroes() -> void:
	var net := NetSession.get_net()
	if net != null and net.active():
		open_lobby()
		return
	_clear_panel("Wer steigt hinab ins Nebelmoor?")
	var today := Time.get_date_string_from_system()
	var best := int(Save.daily.get("best", 0)) if Save.daily.get("date", "") == today else 0
	_button("Modus: %s%s ▸" % [GameData.MODES[Save.mode], " (heute bester: %d)" % best if Save.mode == "daily" else ""], func() -> void:
		var keys := GameData.MODES.keys()
		Save.mode = keys[(keys.find(Save.mode) + 1) % keys.size()]
		Save.save_game()
		open_heroes())
	var curse_b := _button("Fluch: %d / %d ▸" % [Save.curse, Save.curse_max], func() -> void:
		Save.curse = (Save.curse + 1) % (Save.curse_max + 1)
		Save.save_game()
		open_heroes())
	curse_b.tooltip_text = "Je Stufe: Feinde +15 % Leben, +6 % mehr, +10 % Schaden; +10 % Asche. Sieg schaltet die nächste Stufe frei."
	if not Save.run.is_empty():
		var r := Save.run
		var go := Button.new()
		go.custom_minimum_size = Vector2(300, 25)
		go.icon = load(GameData.CHARACTERS[r["character"]]["tex"])
		go.add_theme_constant_override("icon_max_width", 16)
		go.alignment = HORIZONTAL_ALIGNMENT_LEFT
		var at: int = int(r.get("visited", [0]).back())
		go.text = "Lauf fortsetzen – %s\n%s, Stufe %d" % [GameData.CHARACTERS[r["character"]]["name"], GameData.REALMS[at]["name"], int(r.get("level", 1))]
		go.pressed.connect(resume_run)
		_panel_box.add_child(go)
	for id in GameData.CHARACTER_ORDER:
		var c: Dictionary = GameData.CHARACTERS[id]
		var b := Button.new()
		b.custom_minimum_size = Vector2(300, 25)
		b.icon = load(c["tex"])
		b.add_theme_constant_override("icon_max_width", 16)
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		var lock := GameData.hero_lock(id, Save.memories)
		b.disabled = lock != ""
		b.text = "%s – %s\n%s" % [c["name"], GameData.display_name(GameData.start_weapon(id, int(Save.hero_meta(id)["weapon_pick"]))), c["perk"] if lock == "" else lock]
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		b.pressed.connect(func() -> void: open_loadout(id))
		_panel_box.add_child(b)
	if NetSession.get_net() != null:
		_button("Koop online: Spiel hosten", host_coop)
		_button("Koop online: Spiel beitreten", open_join)
	_close_button()
	(_panel_box.get_child(3) as Button).grab_focus()  # first hero or "continue", below mode and curse


## Hero hall: start weapon (1 of 2) and earned skins, then descend.
func open_loadout(id: String) -> void:
	var c: Dictionary = GameData.CHARACTERS[id]
	var meta := Save.hero_meta(id)
	var pick := int(meta["weapon_pick"])
	var skin := int(meta["skin"])
	_clear_panel(c["name"])
	var perk := Label.new()
	perk.text = c["perk"]
	perk.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	perk.custom_minimum_size = Vector2(300, 0)
	_panel_box.add_child(perk)
	for k in 2:
		var w := GameData.start_weapon(id, k)
		var b := _button("%s Waffe: %s" % ["▶" if k == pick else "  ", GameData.display_name(w)], func() -> void:
			Save.set_loadout(id, k, skin)
			Save.save_game()
			open_loadout(id))
		b.tooltip_text = GameData.WEAPONS[w]["desc"]
	for k in GameData.SKINS.size():
		var lock := GameData.skin_lock(id, k, Save.hero_stats)
		var b := _button("%s Skin: %s%s" % ["▶" if k == skin else "  ", GameData.SKINS[k]["name"], "" if lock == "" else " – " + lock], func() -> void:
			Save.set_loadout(id, pick, k)
			Save.save_game()
			open_loadout(id))
		b.icon = load(GameData.skin_tex(id, k))
		b.add_theme_constant_override("icon_max_width", 16)
		b.disabled = lock != ""
	var go := _button("Hinabsteigen", func() -> void: descend(id))
	_button("Zurück", open_heroes)
	_close_button()
	go.grab_focus()


func resume_run() -> void:
	Save.resume = true
	Save.next_character = str(Save.run["character"])
	get_tree().change_scene_to_file("res://scenes/main.tscn")


## A new run replaces any saved one.
func descend(id: String) -> void:
	Save.run = {}
	Save.save_game()
	Save.next_character = id
	get_tree().change_scene_to_file("res://scenes/main.tscn")
