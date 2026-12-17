class_name OptionsMenu
extends CanvasLayer
## Options panel (volumes, fullscreen, screen shake) shared by hub and run. In a run it is also the
## pause menu: Weiter / Lauf aufgeben. Every change is applied and saved at once.

signal closed
signal give_up

var _panel: PanelContainer
var _box: VBoxContainer
var _give_up: Button
var _waiting := ""  # action waiting for its new key
var _key_buttons := {}


func _ready() -> void:
	layer = 20
	process_mode = Node.PROCESS_MODE_ALWAYS
	_panel = PanelContainer.new()
	_panel.theme = Hud.make_theme()
	_panel.set_anchors_preset(Control.PRESET_CENTER)
	_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_panel.grow_vertical = Control.GROW_DIRECTION_BOTH
	_panel.visible = false
	add_child(_panel)
	_box = VBoxContainer.new()
	_box.custom_minimum_size = Vector2(240, 0)
	_panel.add_child(_box)
	var head := Label.new()
	head.text = "Optionen"
	head.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_box.add_child(head)
	_slider("Musik", "music")
	_slider("Effekte", "sfx")
	_check("Vollbild", "fullscreen")
	_check("Bildwackeln", "shake")
	var grid := GridContainer.new()
	grid.columns = 2
	_box.add_child(grid)
	for action: String in PlayerInput.ACTIONS:
		var b := Button.new()
		b.add_theme_font_size_override("font_size", 9)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.pressed.connect(func() -> void:
			_waiting = action
			b.text = "%s: Taste …" % PlayerInput.ACTIONS[action][0])
		grid.add_child(b)
		_key_buttons[action] = b
	_label_keys()
	var keys := Label.new()
	keys.text = "Pfeile bewegen auch · Wählen: 1–3 / Enter\n" + PlayerInput.PAD_HINT
	keys.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	keys.custom_minimum_size = Vector2(240, 0)
	keys.add_theme_font_size_override("font_size", 9)
	_box.add_child(keys)
	var back := Button.new()
	back.text = "Weiter (Esc)"
	back.pressed.connect(close)
	_box.add_child(back)
	_give_up = Button.new()
	_give_up.text = "Lauf aufgeben"
	_give_up.pressed.connect(func() -> void:
		close()
		give_up.emit())
	_box.add_child(_give_up)


func is_open() -> bool:
	return _panel.visible


func open(in_run: bool) -> void:
	_give_up.visible = in_run
	_panel.visible = true
	(_box.get_child(1).get_child(1) as Control).grab_focus()


func close() -> void:
	if not _panel.visible:
		return
	_panel.visible = false
	_waiting = ""
	_label_keys()
	closed.emit()


func _label_keys() -> void:
	for action: String in _key_buttons:
		(_key_buttons[action] as Button).text = "%s: %s" % [PlayerInput.ACTIONS[action][0], PlayerInput.key_name(action)]


## While a key button waits, the next key press becomes its binding (before the UI sees it).
func _input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if _waiting == "" or key == null or not key.pressed or key.echo:
		return
	PlayerInput.rebind(_waiting, key.physical_keycode)
	_waiting = ""
	Save.save_game()
	_label_keys()
	get_viewport().set_input_as_handled()


func _unhandled_input(event: InputEvent) -> void:
	if _panel.visible and (event.is_action_pressed("menu") or event.is_action_pressed("ui_cancel")):
		close()
		get_viewport().set_input_as_handled()


func _changed(id: String, value: Variant) -> void:
	Save.options[id] = value
	Save.apply_options()
	Save.save_game()


func _slider(title: String, id: String) -> void:
	var row := HBoxContainer.new()
	var l := Label.new()
	l.text = title
	l.custom_minimum_size = Vector2(70, 0)
	row.add_child(l)
	var s := HSlider.new()
	s.min_value = 0.0
	s.max_value = 1.0
	s.step = 0.05
	s.value = float(Save.options[id])
	s.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	s.value_changed.connect(func(v: float) -> void: _changed(id, v))
	row.add_child(s)
	_box.add_child(row)


func _check(title: String, id: String) -> void:
	var c := CheckBox.new()
	c.text = title
	c.button_pressed = bool(Save.options[id])
	c.toggled.connect(func(on: bool) -> void: _changed(id, on))
	_box.add_child(c)
