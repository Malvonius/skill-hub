class_name Hud
extends CanvasLayer
## Run HUD: XP bar, HP bar, timer, level, kills; the level-up choice (1 of 3) and the death screen.
## Runs while the tree is paused so the choice can be made.

signal picked(id: String)
signal restart
signal chosen(character_id: String)
signal answered(index: int)

var choosing := false
var _offers: Array[String] = []
var _xp: ProgressBar
var _hp: ProgressBar
var _time: Label
var _info: Label
var _choice: PanelContainer
var _buttons: Array[Button] = []
var _extra_buttons: Array[Button] = []  # reroll, skip
var _end: PanelContainer
var _end_label: Label
var _boss: ProgressBar
var _boss_label: Label
var _boss_tag: CenterContainer  # red name banner when a boss appears
var _boss_tag_name: Label
var _boss_tag_sub: Label
var _boss_tween: Tween
var _select: PanelContainer
var _status: Label
var _banner: Label
var _prompt: PanelContainer
var _prompt_title: Label
var _prompt_body: Label
var _prompt_buttons: Array[Button] = []


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	layer = 10
	var root := Control.new()
	root.set_anchors_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.theme = make_theme()
	add_child(root)

	_xp = _bar(Color(0.45, 0.75, 1.0))
	_xp.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_xp.offset_bottom = 5
	root.add_child(_xp)
	_hp = _bar(Color(0.8, 0.15, 0.2))
	_hp.position = Vector2(6, 10)
	_hp.size = Vector2(90, 6)
	root.add_child(_hp)
	_time = Label.new()
	_time.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_time.position.y = 8
	_time.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_time.add_theme_font_size_override("font_size", 14)
	root.add_child(_time)
	_info = Label.new()
	_info.position = Vector2(6, 18)
	root.add_child(_info)
	_status = Label.new()
	_status.position = Vector2(6, 32)
	_status.add_theme_color_override("font_color", Color(1.0, 0.8, 0.4))
	root.add_child(_status)

	_banner = Label.new()
	_banner.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_banner.position = Vector2(-200, 60)
	_banner.size = Vector2(400, 20)
	_banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_banner.add_theme_font_size_override("font_size", 16)
	_banner.add_theme_color_override("font_color", Color(0.95, 0.85, 0.6))
	_banner.modulate.a = 0.0
	root.add_child(_banner)

	_prompt = _panel(root)
	var pbox := VBoxContainer.new()
	pbox.add_theme_constant_override("separation", 4)
	_prompt.add_child(pbox)
	_prompt_title = Label.new()
	_prompt_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_prompt_title.add_theme_color_override("font_color", Color(1.0, 0.75, 0.35))
	pbox.add_child(_prompt_title)
	_prompt_body = Label.new()
	_prompt_body.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_prompt_body.custom_minimum_size = Vector2(280, 0)
	_prompt_body.add_theme_font_size_override("font_size", 12)
	pbox.add_child(_prompt_body)
	for k in 3:
		var pb := Button.new()
		pb.custom_minimum_size = Vector2(280, 22)
		pb.pressed.connect(_answer.bind(k))
		pbox.add_child(pb)
		_prompt_buttons.append(pb)

	_boss = _bar(Color(0.55, 0.3, 0.8))
	_boss.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_boss.size = Vector2(300, 7)
	_boss.position = Vector2(-150, -16)
	_boss.max_value = 1.0
	_boss.visible = false
	root.add_child(_boss)
	_boss_label = Label.new()
	_boss_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_boss_label.position = Vector2(-150, -32)
	_boss_label.size = Vector2(300, 14)
	_boss_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_boss_label.visible = false
	_boss_label.add_theme_color_override("font_color", Color(1.0, 0.6, 0.45))
	_boss_label.add_theme_color_override("font_outline_color", Color(0.1, 0.02, 0.03))
	_boss_label.add_theme_constant_override("outline_size", 4)
	root.add_child(_boss_label)
	_build_boss_tag(root)

	_select = _panel(root)
	var sel := VBoxContainer.new()
	_select.add_child(sel)
	var head := Label.new()
	head.text = "Wer steigt hinab ins Nebelmoor?"
	head.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	sel.add_child(head)
	for k in GameData.CHARACTER_ORDER.size():
		var id := GameData.CHARACTER_ORDER[k]
		var c: Dictionary = GameData.CHARACTERS[id]
		var b := Button.new()
		b.custom_minimum_size = Vector2(300, 28)
		b.icon = load(c["tex"])
		b.add_theme_constant_override("icon_max_width", 16)
		var lock := GameData.hero_lock(id, Save.memories)
		b.disabled = lock != ""
		b.text = "%d) %s – %s\n%s" % [k + 1, c["name"], GameData.display_name(GameData.start_weapon(id, int(Save.hero_meta(id)["weapon_pick"]))), c["perk"] if lock == "" else lock]
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.pressed.connect(func(): _pick_character(id))
		sel.add_child(b)

	_choice = _panel(root)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	_choice.add_child(box)
	var title := Label.new()
	title.text = "Die Nornen bieten dir an:"
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(title)
	for k in 3:
		var b := Button.new()
		b.custom_minimum_size = Vector2(260, 38)
		b.focus_mode = Control.FOCUS_ALL
		b.pressed.connect(_choose.bind(k))
		box.add_child(b)
		_buttons.append(b)
	var extra := HBoxContainer.new()  # Ahnenschrein charges: reroll and skip
	extra.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_child(extra)
	for id: String in ["@reroll", "@skip"]:
		var e := Button.new()
		e.custom_minimum_size = Vector2(128, 18)
		e.focus_mode = Control.FOCUS_ALL
		e.pressed.connect(func() -> void:
			if choosing:
				picked.emit(id))
		extra.add_child(e)
		_extra_buttons.append(e)

	_end = _panel(root)
	var end_box := VBoxContainer.new()
	_end.add_child(end_box)
	_end_label = Label.new()
	_end_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	end_box.add_child(_end_label)
	var again := Button.new()
	again.text = "Zur Halle der Gefallenen (Enter)"
	again.pressed.connect(func(): restart.emit())
	end_box.add_child(again)


## Shared look: dark panels with a gold double frame, buttons that light up gold, outlined text.
static func make_theme() -> Theme:
	var t := Theme.new()
	t.default_font_size = 10
	var panel := _box(Color(0.06, 0.04, 0.08, 0.95), Color(0.62, 0.47, 0.22), 1, 8)
	panel.shadow_color = Color(0, 0, 0, 0.6)
	panel.shadow_size = 4
	panel.expand_margin_left = 2
	panel.expand_margin_right = 2
	panel.expand_margin_top = 2
	panel.expand_margin_bottom = 2
	t.set_stylebox("panel", "PanelContainer", panel)
	t.set_stylebox("normal", "Button", _box(Color(0.1, 0.08, 0.12, 0.95), Color(0.25, 0.2, 0.28), 1, 4))
	t.set_stylebox("hover", "Button", _box(Color(0.18, 0.12, 0.1, 0.95), Color(0.85, 0.65, 0.3), 1, 4))
	t.set_stylebox("pressed", "Button", _box(Color(0.28, 0.18, 0.08, 0.95), Color(1.0, 0.8, 0.4), 1, 4))
	t.set_stylebox("focus", "Button", _box(Color(0, 0, 0, 0), Color(1.0, 0.78, 0.35), 1, 4))
	t.set_stylebox("disabled", "Button", _box(Color(0.06, 0.05, 0.07, 0.8), Color(0.15, 0.13, 0.16), 1, 4))
	t.set_color("font_hover_color", "Button", Color(1.0, 0.88, 0.6))
	t.set_color("font_focus_color", "Button", Color(1.0, 0.88, 0.6))
	for type in ["Label", "Button"]:
		t.set_color("font_outline_color", type, Color(0, 0, 0, 0.85))
		t.set_constant("outline_size", type, 2)
	return t


static func _box(bg: Color, border: Color, width: int, margin: int) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(width)
	sb.set_corner_radius_all(2)
	sb.set_content_margin_all(margin)
	return sb


func _bar(color: Color) -> ProgressBar:
	var bar := ProgressBar.new()
	bar.show_percentage = false
	var fill := StyleBoxFlat.new()
	fill.bg_color = color
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(0.05, 0.04, 0.07, 0.85)
	bar.add_theme_stylebox_override("fill", fill)
	bar.add_theme_stylebox_override("background", bg)
	return bar


func _panel(root: Control) -> PanelContainer:
	var p := PanelContainer.new()
	p.set_anchors_preset(Control.PRESET_CENTER)
	p.grow_horizontal = Control.GROW_DIRECTION_BOTH
	p.grow_vertical = Control.GROW_DIRECTION_BOTH
	p.visible = false
	root.add_child(p)
	return p


func refresh(time_s: float, level: int, xp: int, xp_need: int, hp: float, max_hp: float, kills: int) -> void:
	_xp.max_value = xp_need
	_xp.value = xp
	_hp.max_value = max_hp
	_hp.value = hp
	_time.text = "%02d:%02d" % [int(time_s) / 60, int(time_s) % 60]
	_info.text = "Stufe %d   Seelen geerntet: %d" % [level, kills]


func show_offers(offers: Array[String], levels: Dictionary) -> void:
	_offers = offers
	choosing = true
	for k in _buttons.size():
		var b := _buttons[k]
		b.visible = k < offers.size()
		if b.visible:
			var id := offers[k]
			var next := int(levels.get(id, 0)) + 1
			var tag := "NEU" if next == 1 else "Stufe %d" % next
			var r: Dictionary = GameData.RARITIES[GameData.rarity(id)]
			b.text = "%d) %s  [%s · %s]\n%s" % [k + 1, GameData.display_name(id), tag, r["name"], GameData.describe(id, next)]
			for c: String in ["font_color", "font_hover_color", "font_focus_color"]:
				b.add_theme_color_override(c, r["color"])
	var labels := ["Neu würfeln (%d)", "Überspringen (%d)"]
	for k in _extra_buttons.size():
		var n := int(levels.get(["@reroll", "@skip"][k], 0))
		_extra_buttons[k].visible = n > 0
		_extra_buttons[k].text = labels[k] % n
	_choice.visible = true
	_buttons[0].grab_focus()


func hide_offers() -> void:
	choosing = false
	_choice.visible = false


## title: replaces the default headline (endings).
func show_end(won: bool, time_s: float, level: int, kills: int, ash: int = 0, title: String = "") -> void:
	if title == "":
		title = "Du kehrst siegreich heim." if won else "Du bist gefallen."
	_end_label.text = "%s\n\nZeit %02d:%02d  ·  Stufe %d  ·  %d Seelen\n+%d Götterasche%s" % [
		title, int(time_s) / 60, int(time_s) % 60, level, kills,
		ash, "" if won else "\nDein Schatten wird im nächsten Lauf auf dich warten."]
	_end.visible = true
	(_end_label.get_parent().get_child(1) as Button).grab_focus()  # gamepad: A goes on


## Generic gambling dialog; emits answered(i). Empty options = body only (animation frames).
func show_prompt(title: String, body: String, options: Array[String]) -> void:
	_prompt_title.text = title
	_prompt_body.text = body
	for k in _prompt_buttons.size():
		var b := _prompt_buttons[k]
		b.visible = k < options.size()
		if b.visible:
			b.text = "%d) %s" % [k + 1, options[k]]
	_prompt.visible = true
	if not options.is_empty():
		_prompt_buttons[0].grab_focus()


func hide_prompt() -> void:
	_prompt.visible = false


## Realm title that fades out after a few seconds.
func banner(text: String) -> void:
	_banner.text = text
	_banner.modulate.a = 1.0
	var tw := create_tween()
	tw.tween_interval(2.5)
	tw.tween_property(_banner, "modulate:a", 0.0, 1.0)


func set_status(text: String) -> void:
	_status.text = text


func _answer(k: int) -> void:
	if _prompt.visible and _prompt_buttons[k].visible:
		answered.emit(k)


func show_select() -> void:
	_select.visible = true
	(_select.get_child(0).get_child(1) as Button).grab_focus()


func _pick_character(id: String) -> void:
	if _select.visible:
		_select.visible = false
		chosen.emit(id)


func _build_boss_tag(root: Control) -> void:
	_boss_tag = CenterContainer.new()
	_boss_tag.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_boss_tag.offset_top = 70
	_boss_tag.custom_minimum_size = Vector2(0, 64)
	_boss_tag.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_boss_tag.visible = false
	root.add_child(_boss_tag)
	var panel := PanelContainer.new()
	var box := StyleBoxFlat.new()
	box.bg_color = Color(0.42, 0.05, 0.07, 0.95)
	box.border_color = Color(0.86, 0.66, 0.26)
	box.set_border_width_all(2)
	box.shadow_color = Color(0, 0, 0, 0.6)
	box.shadow_size = 6
	box.content_margin_left = 22
	box.content_margin_right = 22
	box.content_margin_top = 4
	box.content_margin_bottom = 6
	panel.add_theme_stylebox_override("panel", box)
	_boss_tag.add_child(panel)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 0)
	panel.add_child(col)
	_boss_tag_name = Label.new()
	_boss_tag_name.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_boss_tag_name.add_theme_font_size_override("font_size", 24)
	_boss_tag_name.add_theme_color_override("font_color", Color(1.0, 0.9, 0.7))
	_boss_tag_name.add_theme_color_override("font_outline_color", Color(0.12, 0.02, 0.03))
	_boss_tag_name.add_theme_constant_override("outline_size", 6)
	col.add_child(_boss_tag_name)
	_boss_tag_sub = Label.new()
	_boss_tag_sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_boss_tag_sub.add_theme_font_size_override("font_size", 11)
	_boss_tag_sub.add_theme_color_override("font_color", Color(0.95, 0.75, 0.35))
	col.add_child(_boss_tag_sub)


## god: realm boss ("Gott dieser Welt"); false: a fallen hero's ghost.
func show_boss(boss_name: String, god := true) -> void:
	_boss_label.text = boss_name.to_upper()
	_boss.visible = true
	_boss_label.visible = true
	_boss_tag_name.text = boss_name.to_upper()
	_boss_tag_sub.text = "— GOTT DIESER WELT —" if god else "— GEFALLENER HELD —"
	_boss_tag.visible = true
	_boss_tag.modulate.a = 0.0
	if _boss_tween != null:
		_boss_tween.kill()
	_boss_tween = create_tween().set_pause_mode(Tween.TWEEN_PAUSE_PROCESS)
	_boss_tween.tween_property(_boss_tag, "modulate:a", 1.0, 0.25)
	_boss_tween.tween_interval(2.6)
	_boss_tween.tween_property(_boss_tag, "modulate:a", 0.0, 0.6)
	_boss_tween.tween_callback(_boss_tag.hide)


func boss_hp(frac: float) -> void:
	_boss.value = frac
	if frac <= 0.0:
		_boss.visible = false
		_boss_label.visible = false


func _choose(k: int) -> void:
	if choosing and k < _offers.size():
		picked.emit(_offers[k])


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
		return
	if _select.visible and key.keycode >= KEY_1 and key.keycode < KEY_1 + GameData.CHARACTER_ORDER.size():
		var id := GameData.CHARACTER_ORDER[key.keycode - KEY_1]
		if GameData.hero_lock(id, Save.memories) == "":
			_pick_character(id)
	elif _prompt.visible and key.keycode >= KEY_1 and key.keycode <= KEY_3:
		_answer(key.keycode - KEY_1)
	elif choosing and key.keycode >= KEY_1 and key.keycode <= KEY_3:
		_choose(key.keycode - KEY_1)
	elif _end.visible and (key.keycode == KEY_ENTER or key.keycode == KEY_KP_ENTER):
		restart.emit()
