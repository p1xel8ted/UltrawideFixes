extends Node

const BASE = Vector2(1920, 1080)
const ASPECTS = {"Auto":0, "16:9":16.0/9, "21:9":21.0/9, "21.5:9":21.5/9, "24:10":2.4, "32:10":3.2, "32:9":32.0/9, "48:9":48.0/9}
const CONFIG = "user://UltrawideFix.cfg"
const DISPLAY = "01. Display"
const HUD = "HUD Aspect"
const UI = "UI Aspect"
var config = ConfigFile.new()
var log_file = File.new()
var last_scene = 0
var choices_by_key = {}

func _ready():
	pause_mode = PAUSE_MODE_PROCESS
	log_file.open("user://UltrawideFix.log", File.WRITE)
	config.load(CONFIG)
	for key in [HUD, UI]:
		var choice = config.get_value(DISPLAY, key, "Auto")
		config.set_value(DISPLAY, key, choice if ASPECTS.has(choice) else "Auto")
	OS.vsync_enabled = config.get_value(DISPLAY, "VSync", OS.vsync_enabled)
	config.set_value(DISPLAY, "VSync", OS.vsync_enabled)
	config.set_value("02. General", "Skip Intro", config.get_value("02. General", "Skip Intro", true))
	config.save(CONFIG)
	get_tree().set_screen_stretch(SceneTree.STRETCH_MODE_2D, SceneTree.STRETCH_ASPECT_EXPAND, BASE)
	get_viewport().connect("size_changed", self, "_refresh", [], CONNECT_DEFERRED)
	get_tree().connect("node_added", self, "_added")
	call_deferred("_startup")

func _log(text):
	if log_file.is_open():
		log_file.store_line(text)
		log_file.flush()

func _startup():
	_log("UltrawideFix 0.1.0 for %s %s on %s, Godot %s, Mod Loader %s." % [OS.get_executable_path().get_file(), ProgressData.VERSION, OS.get_name(), Engine.get_version_info().string, ModLoaderStore.MODLOADER_VERSION])
	_log("GPU %s, monitor %s, client %s. Mods %s." % [VisualServer.get_video_adapter_name(), OS.get_screen_size(), OS.window_size, ModLoaderStore.mod_data.keys()])
	_log("VSync %s. Ctrl+U cycles HUD Aspect. Ctrl+P cycles UI Aspect." % OS.vsync_enabled)
	DebugService.no_fullscreen_on_launch = true
	_fullscreen(ProgressData.settings.fullscreen)
	_refresh()

func _fullscreen(enabled):
	# Godot pads the native window by two pixels in nonexclusive mode.
	# The viewport and mouse coordinates still use the monitor dimensions.
	OS.window_use_nonexclusive_fullscreen = true
	if enabled and not OS.window_use_nonexclusive_fullscreen:
		_log("Nonexclusive mode unavailable. Keeping the game windowed.")
		enabled = false
	ProgressData.settings.fullscreen = enabled
	OS.window_fullscreen = enabled
	_log("Fullscreen %s, nonexclusive %s, game size %s." % [OS.window_fullscreen, OS.window_use_nonexclusive_fullscreen, OS.window_size])

func _notification(what):
	if what == MainLoop.NOTIFICATION_WM_FOCUS_IN or what == MainLoop.NOTIFICATION_WM_FOCUS_OUT:
		_log("Focus %s, fullscreen %s, nonexclusive %s, game size %s." % ["in" if what == MainLoop.NOTIFICATION_WM_FOCUS_IN else "out", OS.window_fullscreen, OS.window_use_nonexclusive_fullscreen, OS.window_size])

func _added(node):
	if node.get_parent() == get_tree().root:
		call_deferred("_refresh")
	if node.name == "FullScreenButton":
		node.connect("ready", self, "_hook_button", [node], CONNECT_ONESHOT)

func _hook_button(button):
	for link in button.get_signal_connection_list("toggled"):
		if link.method == "_on_FullScreenButton_toggled":
			button.disconnect("toggled", link.target, link.method)
			button.connect("toggled", self, "_fullscreen")
			_log("Routed %s to borderless." % button.get_path())
			call_deferred("_video_options", button.get_parent())

func _video_options(video):
	if not is_instance_valid(video):
		return
	var row = HBoxContainer.new()
	row.name = "UltrawideOptions"
	video.add_child(row)
	for key in [HUD, UI]:
		var picker = OptionButton.new()
		picker.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		picker.add_font_override("font", load("res://resources/fonts/actual/base/font_32_outline.tres"))
		picker.connect("item_selected", self, "_selected", [key])
		row.add_child(picker)
		choices_by_key[key] = picker
	var sync = CheckButton.new()
	sync.text = "VSync"
	sync.pressed = OS.vsync_enabled
	sync.connect("toggled", self, "_sync")
	row.add_child(sync)
	_update_options(get_viewport().get_visible_rect().size)

func _sync(enabled):
	OS.vsync_enabled = enabled
	config.set_value(DISPLAY, "VSync", enabled)
	config.save(CONFIG)
	_log("VSync set to %s. Game frame limit %s." % [OS.vsync_enabled, Engine.target_fps])

func _selected(index, key):
	var picker = choices_by_key[key]
	config.set_value(DISPLAY, key, picker.get_item_metadata(index))
	config.save(CONFIG)
	_refresh()

func _choices(size):
	var result = ["Auto"]
	for label in ASPECTS:
		if label != "Auto" and ASPECTS[label] * size.y < size.x - 1:
			result.append(label)
	return result

func _update_options(size):
	var choices = _choices(size)
	for key in choices_by_key:
		var picker = choices_by_key[key]
		if not is_instance_valid(picker):
			continue
		picker.clear()
		for label in choices:
			picker.add_item(key + "  " + label)
			picker.set_item_metadata(picker.get_item_count() - 1, label)
		picker.select(max(0, choices.find(config.get_value(DISPLAY, key))))

func _input(event):
	if not event is InputEventKey or not event.pressed or event.echo or not event.control or event.alt or event.shift or event.meta or not OS.is_window_focused():
		return
	if event.scancode != KEY_U and event.scancode != KEY_P:
		return
	var key = HUD if event.scancode == KEY_U else UI
	var size = get_viewport().get_visible_rect().size
	var choices = _choices(size)
	var index = choices.find(config.get_value(DISPLAY, key))
	config.set_value(DISPLAY, key, choices[(index + 1) % choices.size()])
	config.save(CONFIG)
	get_tree().set_input_as_handled()
	_refresh()

func _width(key, size):
	var aspect = ASPECTS[config.get_value(DISPLAY, key)]
	return min(size.x, round(size.y * aspect)) if aspect else size.x

func _box(control, origin, size):
	control.set_anchors_and_margins_preset(Control.PRESET_TOP_LEFT)
	control.rect_position = origin
	control.rect_size = size

func _refresh():
	var scene = get_tree().current_scene
	if not is_instance_valid(scene):
		return
	var size = get_viewport().get_visible_rect().size
	if size.x < 1 or size.y < 1:
		return
	var ui = Vector2(_width(UI, size), size.y)
	var hud = Vector2(_width(HUD, size), size.y)
	var offset = (size - ui) / 2
	_update_options(size)
	# Use the expanded dimensions for popup placement and camera tracking.
	# Main has already initialized the wave and its projectile bounds.
	if scene.name in ["Shop", "CoopShop", "Main"]:
		if not scene.is_connected("tree_exiting", self, "_restore_dimensions"):
			scene.connect("tree_exiting", self, "_restore_dimensions", [Vector2(Utils.project_width, Utils.project_height)])
		Utils.project_width = int(size.x)
		Utils.project_height = int(size.y)
	if last_scene != scene.get_instance_id():
		last_scene = scene.get_instance_id()
		_log("Loaded %s at %s ms. Camera %s, HUD %s, menus %s." % [scene.name, OS.get_ticks_msec(), scene.has_node("Camera"), scene.has_node("UI/HUD"), scene.has_node("Menus")])
		# Keep the game's save checks and animation_finished callback intact.
		if scene.name == "Pause" and scene.has_node("AnimationPlayer"):
			var player = scene.get_node("AnimationPlayer")
			var skip = config.get_value("02. General", "Skip Intro")
			if skip and player.has_animation("start"):
				player.playback_speed = 200.0
			_log("Skip Intro %s. Startup animation speed %s." % [skip, player.playback_speed])
	_log("%s client %s, viewport %s. HUD %s (%s), UI %s (%s)." % [scene.name, OS.window_size, size, config.get_value(DISPLAY, HUD), hud.x, config.get_value(DISPLAY, UI), ui.x])
	if scene.name == "Main":
		_box(scene.get_node("UI/HUD"), (size - hud) / 2, hud)
		var bg = scene.get_node("CanvasLayer/Background")
		# The gradient is rotated clockwise by the game.
		_box(bg, Vector2(size.x, 0), Vector2(size.y, size.x))
		_pause_layout(scene.get_node("UI/PauseMenu"), offset.x)
		for path in ["UI/UpgradesUI", "UI/CoopUpgradesUI"]:
			var upgrades = scene.get_node_or_null(path)
			if upgrades:
				_box(upgrades, offset, ui)
				if upgrades._block_background and upgrades._block_background.get_parent() == upgrades:
					_box(upgrades._block_background, -offset, size)
	elif scene.name == "TitleScreen":
		_box(scene.get_node("Menus"), offset, ui)
		var art = scene.get_node("AnimatedBackgroundContainer")
		_box(art, (size - BASE) / 2, BASE)
		_extend_art(art, size)
	elif scene is Control and scene.has_node("Background"):
		_box(scene, offset, ui)
		var background = scene.get_node("Background")
		if background is TextureRect:
			background.expand = true
			background.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
		_box(background, -offset, size)
		# The solo shop has two fixed columns. Moving their common parent
		# keeps both columns and their buttons together at every aspect.
		if scene.name == "Shop" and scene.has_node("Content/MarginContainer"):
			scene.get_node("Content/MarginContainer").rect_position = (ui - BASE) / 2
		if scene.has_node("Content/BlockBackground"):
			_box(scene.get_node("Content/BlockBackground"), -offset, size)
		if scene.has_node("PauseMenu"):
			var pause = scene.get_node("PauseMenu")
			_box(pause, -offset, size)
			_pause_layout(pause, offset.x)

func _restore_dimensions(original):
	Utils.project_width = int(original.x)
	Utils.project_height = int(original.y)

func _pause_layout(pause, inset):
	var panel = pause.get_stylebox("panel").duplicate()
	panel.content_margin_left = inset
	panel.content_margin_right = inset
	pause.add_stylebox_override("panel", panel)

func _extend_art(art, size):
	var fill = art.get_node_or_null("Extensions")
	if not fill:
		fill = ColorRect.new()
		fill.name = "Extensions"
		fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
		fill.material = ShaderMaterial.new()
		fill.material.shader = load(OS.get_executable_path().get_base_dir().plus_file("UltrawideFix.shader"))
		art.add_child(fill)
	_box(fill, (BASE - size) / 2, size)
	fill.visible = size != BASE
	fill.material.set_shader_param("extent", BASE / size * 0.5)
