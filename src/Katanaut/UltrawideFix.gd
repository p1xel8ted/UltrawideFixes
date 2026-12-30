extends Node
# Katanaut Ultrawide Fix. Loaded beside the game through override.cfg.

const VERSION: String = "0.1.0"
const BASE: Vector2 = Vector2(640, 360)
const CONFIG: String = "user://UltrawideFix.cfg"
const LOG: String = "user://UltrawideFix.log"
const SECOND_LOG: String = "user://UltrawideFix-2.log"
const DISPLAY: String = "01. Display"
const GENERAL: String = "02. General"
const INTERNAL: String = "99. Internal"
const HUD: String = "HUD Aspect"
const LIMIT: String = "Frame Rate Limit"
const TARGETS: String = "Ability Targets"
const FULL: String = "Full View"
const ORIGINAL: String = "Original"
const SKIP: String = "Skip Intro"
const WIDE_SET: String = "Ultrawide Turned On"
const ASPECTS: Dictionary = {"Auto": 0.0, "16:9": 16.0 / 9, "21:9": 21.0 / 9, "21.5:9": 21.5 / 9, "32:9": 32.0 / 9}
# Text laid out for 640x360 outside the menus.
const NOTICES: Array[String] = ["blood_alter_label.tscn", "on_screen_message.tscn", "level_3_99.tscn", "intro.tscn"]
const RATES: Array[int] = [30, 60, 90, 120, 144, 165, 240, 360]

var config: ConfigFile = ConfigFile.new()
var log_file: FileAccess
var canvas: Vector2 = BASE
var shift: Vector2 = Vector2.ZERO
var inset: float = 0.0
var layers: Array[Dictionary] = []
var fits: Array[Dictionary] = []
var backdrops: Array[Dictionary] = []
var promo: Node2D
var hud_layer: CanvasLayer
var room: CanvasItem
var leftovers: Array
var room_gone: bool = false
var limits: Vector4i
var limits_set: Vector4i
var label: Label
var label_time: float = 0.0
var states: Dictionary = {}

# Keep the game's target list, including its small margin around the view.
# Only the attacks described as hitting every enemy in sight use this list.
class PlayerTargeting extends "res://scenes/game/characters/player/player.gd":
	var fix: Node

	func _onscreen_ability_targets() -> Array[Node2D]:
		var selected: Array[Node2D] = super()
		var view: Rect2 = get_viewport_rect()
		if fix.config.get_value(DISPLAY, TARGETS) != FULL or view.size == BASE or not get_viewport().get_camera_2d():
			return selected
		for enemy: Node2D in get_tree().get_nodes_in_group("enemy"):
			if not "is_dead" in enemy or enemy.is_dead or enemy.is_in_group("ability_no_target"):
				continue
			if enemy.is_visible_in_tree() and view.has_point(enemy.get_global_transform_with_canvas().origin) and not selected.has(enemy):
				selected.append(enemy)
		return selected

# The game briefly switches to exclusive fullscreen even on the way to Windowed.
class WindowOptions extends "res://scenes/menu/general/window_mode.gd":
	var fix: Node

	func _ready() -> void:
		check_box_1.hide()
		var above: Control = check_box_1.get_node(check_box_1.focus_neighbor_top)
		above.focus_neighbor_bottom = above.get_path_to(check_box_2)
		check_box_2.focus_neighbor_top = check_box_2.get_path_to(above)
		super()

	func _load_data() -> void:
		if GameSettings._get_window_mode_index() == 0:
			GameSettings._set_window_mode_index(3)
			fix.say("Changed saved exclusive fullscreen to borderless fullscreen.")
		super()

	func _on_option_button_item_selected(index: int) -> void:
		if index == 0:
			reset_buttons()
			check_box_4.button_pressed = true
			index = 3
		fix.say("Window Mode changed to %s." % WINDOW_MODE_ARRAY[index])
		if index == 3:
			super(index)
			return
		GameSettings._set_window_mode_index(index)
		var screen: int = DisplayServer.window_get_current_screen()
		var rect: Rect2i = DisplayServer.screen_get_usable_rect(screen)
		if index == 2:
			rect = Rect2i(DisplayServer.screen_get_position(screen), DisplayServer.screen_get_size(screen) - Vector2i.ONE)
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
		DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_BORDERLESS, index == 2)
		if index == 1:
			rect.size -= DisplayServer.window_get_size_with_decorations() - DisplayServer.window_get_size()
			rect.position += DisplayServer.window_get_position() - DisplayServer.window_get_position_with_decorations()
		DisplayServer.window_set_size(rect.size)
		DisplayServer.window_set_position(rect.position)
		InputHelper.apply_mouse_mode()

# The game's own HUD placement, without its 21:9 cap and its drop to 16:9 in menus.
class Placement extends "res://globals/wide_screen.gd":
	var fix: Node

	func _process(_delta: float) -> void:
		pass

	func gameplay_view_size(viewport_size: Vector2) -> Vector2:
		return super(viewport_size.min(Vector2(BASE_SIZE)))

	func shift_for(node: Node) -> float:
		var layer: CanvasLayer = fix.layer_of(node)
		if layer and layer.has_meta(&"uw_centred"):
			return fix.shift.x if node == layer else 0.0
		var extra: float = fix.canvas.x - BASE_SIZE.x
		var right: bool = not node.is_in_group(CENTER_GROUP)
		if layer == fix.hud_layer and node != layer:
			return floorf(extra - 2 * fix.inset if right else extra / 2 - fix.inset)
		return floorf(extra - fix.inset if right else extra / 2)

	func placed_position(node: Node) -> Vector2:
		var home: Vector2 = base_position(node)
		var layer: CanvasLayer = fix.layer_of(node)
		var down: float = 0.0
		if layer and layer.has_meta(&"uw_centred"):
			return home
		if layer != fix.hud_layer and not node.is_in_group(RIGHT_GROUP):
			down = fix.shift.y
		elif home.y > BASE_SIZE.y / 2.0:
			down = fix.canvas.y - BASE_SIZE.y
		return home + Vector2(shift_for(node), floorf(down))

	func _place(node: Node) -> void:
		# Voidthorn is created from the already repositioned stamina bar.
		# Store its original height before the game uses it to place particles.
		if node is ProgressBar and node.get_parent() == fix.hud_layer and node == fix.hud_layer.voidthorn_bar and not node.has_meta(BASE_POSITION_META):
			var stamina: ProgressBar = fix.hud_layer.stamina_bar
			var home: Vector2 = node.position
			home.y += base_position(stamina).y - stamina.position.y
			node.set_meta(BASE_POSITION_META, home)
			fix.say("Voidthorn meter starts at %s before HUD placement." % home)
		super(node)
		if node is CanvasLayer and node.name == &"MiniMap":
			node.offset.y = floorf(fix.shift.y if node.is_in_group(CENTER_GROUP) else fix.canvas.y - BASE_SIZE.y)

	func place_all() -> void:
		_applied_width = int(fix.canvas.x)
		for node: Node in get_tree().get_nodes_in_group(RIGHT_GROUP) + get_tree().get_nodes_in_group(CENTER_GROUP):
			_place(node)

func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	process_priority = 1000
	log_file = _open_log()
	config.load(CONFIG)
	var choice: String = str(config.get_value(DISPLAY, HUD, "Auto"))
	config.set_value(DISPLAY, HUD, choice if ASPECTS.has(choice) else "Auto")
	config.set_value(DISPLAY, LIMIT, maxi(0, int(config.get_value(DISPLAY, LIMIT, 0))))
	var targets: String = str(config.get_value(DISPLAY, TARGETS, FULL))
	config.set_value(DISPLAY, TARGETS, ORIGINAL if targets == ORIGINAL else FULL)
	config.set_value(GENERAL, SKIP, bool(config.get_value(GENERAL, SKIP, true)))
	_header()
	if not config.get_value(INTERNAL, WIDE_SET, false):
		say("First launch: the game's Ultrawide option was %s, changed to On." % _option())
		GameSettings._set_wide_screen_index(0)
		config.set_value(INTERNAL, WIDE_SET, true)
	config.save(CONFIG)
	_make_label()
	WideScreen.set_script(Placement)
	WideScreen.fix = self
	WideScreen.set_process(true)
	say("HUD placement: replaced the game's WideScreen script. Its widest view was 860 of 360 units, now it follows the window.")
	_apply_limit()
	for node: Node in get_tree().root.find_children("*", "", true, false):
		_added(node)
	get_tree().node_added.connect(_added)
	get_tree().process_frame.connect(_frame)
	RenderingServer.frame_pre_draw.connect(_repeat_backdrops)

# Do not truncate the previous log until its backup has succeeded.
func _open_log() -> FileAccess:
	if FileAccess.file_exists(LOG):
		var previous := FileAccess.open(LOG, FileAccess.READ_WRITE)
		if previous and DirAccess.copy_absolute(LOG, LOG + ".bak") == OK and previous.resize(0) == OK:
			return previous
	else:
		var fresh := FileAccess.open(LOG, FileAccess.WRITE)
		if fresh:
			return fresh
	return FileAccess.open(SECOND_LOG, FileAccess.WRITE)

func say(text: String) -> void:
	if log_file:
		log_file.store_line("[%9.3f] %s" % [Time.get_ticks_msec() / 1000.0, text])
		log_file.flush()

# Logs a line only when it differs from the last one about the same thing.
func say_change(about: String, text: String) -> void:
	if states.get(about) != text:
		states[about] = text
		say(text)

func _header() -> void:
	var exe: String = OS.get_executable_path()
	say("Katanaut Ultrawide Fix %s, release script loaded by Godot's override.cfg autoload." % VERSION)
	if log_file and log_file.get_path().get_file() == SECOND_LOG.get_file():
		say("Could not open or back up the main log. Using the second log for this launch.")
	say("Game: %s %s, %d bytes, dated %s, Godot %s." % [exe.get_file(), Global.version, FileAccess.open(exe, FileAccess.READ).get_length(), Time.get_datetime_string_from_unix_time(FileAccess.get_modified_time(exe), true), Engine.get_version_info().string])
	var wine: bool = OS.has_environment("WINEPREFIX") or OS.has_environment("STEAM_COMPAT_DATA_PATH")
	say("System: %s %s%s. GPU %s, %s %s." % [OS.get_name(), OS.get_version(), " through Wine or Proton" if wine else "", RenderingServer.get_video_adapter_name(), RenderingServer.get_current_rendering_driver_name(), RenderingServer.get_video_adapter_api_version()])
	for i: int in DisplayServer.get_screen_count():
		say("Monitor %d: %s at %.0f Hz%s." % [i, DisplayServer.screen_get_size(i), DisplayServer.screen_get_refresh_rate(i), ", main" if i == DisplayServer.get_primary_screen() else ""])
	var mods := PackedStringArray()
	for file: String in DirAccess.get_files_at(exe.get_base_dir()):
		if file.get_extension().to_lower() in ["dll", "asi", "gd", "pck"] and file != "UltrawideFix.gd":
			mods.append(file)
	say("Game libraries, scripts and packs beside the executable: %s." % ", ".join(mods))
	for key: String in [HUD, LIMIT, TARGETS]:
		say("Setting %s = %s." % [key, _shown(key)])
	say("Setting %s = %s." % [SKIP, config.get_value(GENERAL, SKIP)])
	_shortcuts()

func _option() -> String:
	return "On" if GameSettings._get_wide_screen_index() == 0 else "Off"

func _shown(key: String) -> String:
	var value: Variant = config.get_value(DISPLAY, key)
	return "Unlimited" if key == LIMIT and value == 0 else str(value)

# View size

func _frame() -> void:
	var root: Window = get_tree().root
	var wide: bool = Global.is_steamdeck or GameSettings._get_wide_screen_index() == 0
	var aspect: Window.ContentScaleAspect = Window.CONTENT_SCALE_ASPECT_EXPAND if wide else Window.CONTENT_SCALE_ASPECT_KEEP
	if root.content_scale_aspect != aspect or root.content_scale_size != Vector2i(BASE):
		say("View: the game asked for scaling mode %d on %s, set to %d on 640x360 (Ultrawide option %s)." % [root.content_scale_aspect, root.content_scale_size, aspect, _option()])
		root.content_scale_size = Vector2i(BASE)
		root.content_scale_aspect = aspect
	var size: Vector2 = root.get_visible_rect().size
	if size.x >= 1 and size.y >= 1 and size != canvas:
		canvas = size
		_refresh()
	say_change("window", "Window: %s, mode %d, borderless %s, VSync %d, %.0f Hz." % [root.size, DisplayServer.window_get_mode(), DisplayServer.window_get_flag(DisplayServer.WINDOW_FLAG_BORDERLESS), DisplayServer.window_get_vsync_mode(), DisplayServer.screen_get_refresh_rate()])
	_fit_camera()
	# The promo card lays itself out from the screen corner. This gives it the 16:9 corner.
	if is_instance_valid(promo):
		promo.position = 2 * shift

func _process(delta: float) -> void:
	if is_instance_valid(promo):
		promo.position = Vector2.ZERO
	if is_instance_valid(room):
		_follow_room()
	if label.visible:
		label_time -= delta
		label.visible = label_time > 0

func _refresh() -> void:
	shift = ((canvas - BASE) / 2).floor()
	inset = floorf((canvas.x - _hud_width()) / 2)
	say("View is %s of the game's units (stock 640x360) in a %s window. Menus moved by %s, HUD %s is %.0f wide." % [canvas, get_tree().root.size, shift, _shown(HUD), canvas.x - 2 * inset])
	if canvas == BASE:
		say("The view is 16:9, so nothing is moved.")
	for list: Array[Dictionary] in [layers, fits]:
		for i: int in range(list.size() - 1, -1, -1):
			if is_instance_valid(list[i].node):
				_fit(list[i])
			else:
				list.remove_at(i)
	WideScreen.place_all()
	if is_instance_valid(promo):
		promo.layout_dirty = true

func _hud_width() -> float:
	var aspect: float = ASPECTS[config.get_value(DISPLAY, HUD)]
	return minf(canvas.x, roundf(canvas.y * aspect)) if aspect > 0 else canvas.x

# A room narrower than the view would sit against one side of the screen. Centre it.
func _fit_camera() -> void:
	var camera: Camera2D = Global.camera if is_instance_valid(Global.camera) else null
	if camera == null or not camera.is_inside_tree():
		return
	var now: Vector4i = Vector4i(camera.limit_left, camera.limit_top, camera.limit_right, camera.limit_bottom)
	if now != limits_set:
		limits = now
	var view: Vector2 = canvas / camera.zoom
	var fit: Vector4i = limits
	if limits.z - limits.x < view.x:
		fit.x = floori((limits.x + limits.z - view.x) / 2)
		fit.z = ceili((limits.x + limits.z + view.x) / 2)
	if limits.w - limits.y < view.y:
		fit.y = floori((limits.y + limits.w - view.y) / 2)
		fit.w = ceili((limits.y + limits.w + view.y) / 2)
	if fit != now:
		camera.limit_left = fit.x
		camera.limit_top = fit.y
		camera.limit_right = fit.z
		camera.limit_bottom = fit.w
		say_change("camera", "Camera: room limits %s are smaller than the view, centred." % limits)
	limits_set = fit

# Menus and overlays

func layer_of(node: Node) -> CanvasLayer:
	while node and not node is CanvasLayer:
		node = node.get_parent()
	return node

func _added(node: Node) -> void:
	var path: String = node.scene_file_path
	if node.name == &"WindowMode" and node.get_script() == preload("res://scenes/menu/general/window_mode.gd"):
		node.set_script(WindowOptions)
		node.fix = self
		say("Found Window Mode. Windowed modes now switch directly, and fullscreen uses borderless.")
	elif path == "res://scenes/game/characters/player/player.tscn" and node.get_script() == preload("res://scenes/game/characters/player/player.gd"):
		# Changing the script resets the three jump settings stored in the scene.
		var jump_height: float = node.jump_height
		var jump_time_to_peak: float = node.jump_time_to_peak
		var jump_time_to_descent: float = node.jump_time_to_descent
		node.set_script(PlayerTargeting)
		node.fix = self
		node.jump_height = jump_height
		node.jump_time_to_peak = jump_time_to_peak
		node.jump_time_to_descent = jump_time_to_descent
		say("Found player targeting for Hookstorm, the time rupture and blade dance. Using %s." % _shown(TARGETS))
	elif node.name == &"SettingsTabContainer":
		node.ready.connect(_shortcuts, CONNECT_ONE_SHOT)
	if path and node.owner == null and (path.begins_with("res://scenes/menu/") or node.get_parent() == Global.levels):
		say_change("loaded", "Loaded %s." % path.trim_prefix("res://scenes/"))
	if node is ParallaxLayer:
		backdrops.append({"node": node, "scale": node.scale, "copies": 0})
	elif path == "res://scenes/menu/main_menu.tscn" or path == "res://scenes/menu/splash.tscn":
		_centre(node)
	elif path == "res://globals/main_shader_init_scene.tscn":
		_cover_boot(node)
	elif path == "res://scenes/menu/general/othercrown_promo.tscn":
		promo = node
		promo.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	elif path == "res://scenes/game/levels/level_assets/hud.tscn":
		_take_hud(node)
	elif path.ends_with("/post_game_colony.tscn"):
		# Past the picture's own edge Godot repeats its last row, which is plain sky or ground.
		for picture: Sprite2D in node.find_children("*", "Sprite2D"):
			picture.texture_repeat = CanvasItem.TEXTURE_REPEAT_DISABLED
			picture.region_enabled = true
			picture.region_rect = Rect2(0, -BASE.y, picture.texture.get_width(), 3 * BASE.y)
			picture.offset.y = -BASE.y
		say("Colony view found. Its sky and ground now carry on past the 360 the game draws, the view is %.0f high." % canvas.y)
	elif path.ends_with("/boss_4.tscn"):
		_hide_with(node.get_node("Tiles"), [node.get_node("ElevatorNextLevel")])
	elif path.ends_with("/boss_7.tscn"):
		_hide_with(node.get_node("NeverOpenBossDoorOneWayCoreBOsses"), [node.get_node("ElevatorNextLevel")] + node.find_children("RedLightFixture*", "", false) + node.find_children("BossNote", "", false))
	elif node.name == &"SkipFinaleVbox":
		# The game boxes this scene to 16:9, so it never marked the prompt as a right-hand one.
		WideScreen.set_group(node, WideScreen.RIGHT_GROUP)
	elif hud_layer and node.owner == null and hud_layer.is_ancestor_of(node):
		_hud_effect(node)
	elif node is CanvasLayer and path.get_file() in NOTICES:
		_centre(node)
	elif node is CanvasLayer and node.owner:
		var from: String = node.owner.scene_file_path
		if from.begins_with("res://scenes/menu/") or from.get_file() in NOTICES or (from.ends_with("/final_scene.tscn") and node.name == &"EndingCanvas"):
			_centre(node)

# The endings hide the boss room but leave its lift and lights, which are out of sight at 16:9.
func _hide_with(tiles: CanvasItem, parts: Array) -> void:
	room = tiles
	leftovers = parts
	room_gone = false

func _follow_room() -> void:
	var gone: bool = not room.visible or room.modulate.a < 0.5
	if gone == room_gone:
		return
	room_gone = gone
	for part: Variant in leftovers:
		if is_instance_valid(part):
			if gone:
				part.set_meta(&"uw_visible", part.visible)
			part.visible = not gone and part.get_meta(&"uw_visible", true)
	say("Boss room %s, so are %d parts the game leaves behind." % ["hidden" if gone else "shown", leftovers.size()])

# Keeps a 640x360 menu in the middle and stretches its shades over the whole screen.
func _centre(area: Node) -> void:
	# The katana menu shakes its layer back to zero, so there the contents move instead.
	var inside: bool = area.owner != null and area.owner.scene_file_path.ends_with("/katana_menu.tscn")
	if area is CanvasLayer:
		area.set_meta(&"uw_centred", true)
	if not inside:
		_remember(layers, {"node": area, "kind": "move"})
	_collect(area, "inside" if inside else "menu", Transform2D.IDENTITY, BASE)

# The boot screen's black panel carries the animated logo, so it can't be stretched. A wider one goes behind the logo.
func _cover_boot(node: Node) -> void:
	_remember(layers, {"node": node, "kind": "move"})
	var panel: ColorRect = node.get_node("ColorRect")
	var back: ColorRect = ColorRect.new()
	back.color = Color.BLACK
	panel.add_child(back)
	panel.move_child(back, 0)
	_remember(fits, {"node": back, "kind": "cover", "place": "nested", "local": Transform2D(0, panel.position), "parent": panel.size})
	say("Boot screen centred, with black behind it to the screen edges.")
	node.get_node("AnimationPlayer").animation_started.connect(_logos_started.bind(node))

# Ends the logos the way the game does when they have played out. Its loading bar comes first and stays.
func _logos_started(animation: StringName, boot: Node) -> void:
	if animation != &"default":
		return
	if config.get_value(GENERAL, SKIP):
		boot.animation_finished = true
	say("Logos started after loading, %s." % ("skipped" if config.get_value(GENERAL, SKIP) else "left to play"))

func _collect(area: Node, place: String, local: Transform2D, parent: Vector2) -> void:
	for child: Node in area.get_children():
		if child is Control:
			var a: Vector4 = Vector4(child.anchor_left, child.anchor_top, child.anchor_right, child.anchor_bottom)
			var from: Vector2 = Vector2(a.x, a.y) * parent + Vector2(child.offset_left, child.offset_top)
			var to: Vector2 = Vector2(a.z, a.w) * parent + Vector2(child.offset_right, child.offset_bottom)
			var drawn: Rect2 = local * Rect2(from, (to - from) * child.scale)
			if child is ColorRect and drawn.grow(1).encloses(Rect2(Vector2.ZERO, BASE)):
				child.offset_left = 0
				child.offset_top = 0
				child.offset_right = 0
				child.offset_bottom = 0
				_remember(fits, {"node": child, "kind": "cover", "place": place, "local": local, "parent": parent})
				continue
			if place != "nested":
				_remember(fits, {"node": child, "kind": "anchor", "place": place, "anchors": a})
			if a == Vector4(0, 0, 1, 1):
				_collect(child, "nested", local * Transform2D(0, child.scale, 0, from), to - from)
		elif place == "nested":
			continue
		elif child is Sprite2D and child.texture:
			var size: Vector2 = child.texture.get_size() / Vector2(child.hframes, child.vframes) * child.scale
			if size.x >= BASE.x - 1 and size.y >= BASE.y - 1 and not child.region_enabled:
				_remember(fits, {"node": child, "kind": "scale", "scale": child.scale})
		elif child is Node2D and not child is ParallaxLayer:
			_collect(child, place, local * child.transform, parent)

func _remember(list: Array[Dictionary], item: Dictionary) -> void:
	list.append(item)
	_fit(item)

func _fit(item: Dictionary) -> void:
	var node: Node = item.node
	match item.kind:
		"hud":
			node.offset.x = inset
		"screen":
			node.position.x = -inset
		"band":
			node.anchor_left = -inset / canvas.x
			node.anchor_right = (canvas.x - inset) / canvas.x
		"move":
			node.set("offset" if node is CanvasLayer else "position", shift)
			# Otherwise the game glides it there from its old place.
			if node is Node2D:
				node.reset_physics_interpolation()
		"scale":
			node.scale = item.scale * maxf(canvas.x / BASE.x, canvas.y / BASE.y)
		"anchor":
			var a: Vector4 = item.anchors
			var origin: Vector2 = shift if item.place == "inside" else Vector2.ZERO
			var size: Vector2 = BASE
			if item.place == "hud":
				size = Vector2(canvas.x - 2 * inset, canvas.y)
				# The perk text hangs from the top edge but belongs with the bottom of the HUD.
				if node.name == &"PerkBox":
					origin.y = canvas.y - BASE.y
			_anchor(node, Rect2(origin + Vector2(a.x, a.y) * size, Vector2(a.z - a.x, a.w - a.y) * size), canvas)
		"cover":
			var origin: Vector2 = -shift
			if item.place == "inside":
				origin = Vector2.ZERO
			elif item.place == "hud":
				origin = Vector2(-inset, 0)
			var box: Rect2 = item.local.affine_inverse() * Rect2(origin, canvas)
			_anchor(node, Rect2(box.position, box.size / node.scale), item.parent if item.place == "nested" else canvas)

# Only the anchors change. The game animates positions and offsets itself.
# An anchor that passes the opposite one has to push it, or Godot holds it back.
func _anchor(node: Control, box: Rect2, parent: Vector2) -> void:
	node.set_anchor(SIDE_LEFT, box.position.x / parent.x, true)
	node.set_anchor(SIDE_TOP, box.position.y / parent.y, true)
	node.set_anchor(SIDE_RIGHT, box.end.x / parent.x, true)
	node.set_anchor(SIDE_BOTTOM, box.end.y / parent.y, true)

func _take_hud(node: Node) -> void:
	hud_layer = node
	var map: CanvasLayer = node.get_node("MiniMap")
	map.get_node("MinimapAnimationPlayer").animation_started.connect(_map_animation.bind(map))
	say("HUD found, %d parts. Placing it %.0f units in from the sides." % [node.get_child_count(), inset])
	_remember(layers, {"node": node, "kind": "hud"})
	for child: Node in node.get_children():
		if not child is Control:
			continue
		var a: Vector4 = Vector4(child.anchor_left, child.anchor_top, child.anchor_right, child.anchor_bottom)
		if child.name == &"LevelPanel":
			_remember(fits, {"node": child, "kind": "cover", "place": "hud", "local": Transform2D.IDENTITY})
		elif a != Vector4.ZERO:
			_remember(fits, {"node": child, "kind": "anchor", "place": "hud", "anchors": a})

# The teleporter uses its own animation and never sets the ordinary map's zoom flag.
func _map_animation(animation: StringName, map: CanvasLayer) -> void:
	if animation == &"zoom_in_teleport":
		WideScreen.set_group(map, WideScreen.CENTER_GROUP)
		say("Teleporter map opened. Centred its controls at offset %s." % map.offset)
	elif animation in [&"zoom_out", &"RESET"] and not map.is_zoomed and map.is_in_group(WideScreen.CENTER_GROUP):
		WideScreen.set_group(map, WideScreen.RIGHT_GROUP)
		say("Teleporter map closed. Returned the minimap to HUD offset %s." % map.offset)

# Effects the game adds to the HUD while playing.
func _hud_effect(node: Node) -> void:
	var script: Script = node.get_script()
	if script and script.resource_path.ends_with("/currency_flight.gd"):
		# It works in screen positions, so it must not move in with the HUD.
		_remember(layers, {"node": node, "kind": "screen"})
	elif node is ColorRect and node.get_parent() == hud_layer:
		# The band behind the combo banner. The game sets its place after adding it.
		_remember.call_deferred(fits, {"node": node, "kind": "band"})
	elif node is Sprite2D and node.get_parent().get_parent() == hud_layer and node.get_parent().is_in_group(WideScreen.CENTER_GROUP):
		_start_outside.call_deferred(node)

# Combo icons slide in from just past the 16:9 edges. Start them past the real ones.
func _start_outside(icon: Sprite2D) -> void:
	if icon.position.x < 0 or icon.position.x > BASE.x:
		icon.position.x += shift.x * signf(icon.position.x)
		say_change("combo", "Combo banner: icons start %.0f units further out, band spans the whole %.0f wide view." % [shift.x, canvas.x])

# Backdrops

# Godot draws two copies of a repeating backdrop, which only covers 16:9. Draw enough for the view.
func _repeat_backdrops() -> void:
	for i: int in range(backdrops.size() - 1, -1, -1):
		var item: Dictionary = backdrops[i]
		if not is_instance_valid(item.node):
			backdrops.remove_at(i)
			continue
		var layer: ParallaxLayer = item.node
		var gap: Vector2 = layer.motion_mirroring * item.scale
		if canvas == BASE or gap == Vector2.ZERO or not layer.is_visible_in_tree():
			continue
		var step: Vector2 = layer.motion_mirroring * layer.scale
		var copies: int = 1
		for axis: int in 2:
			if step[axis] > 0:
				copies = maxi(copies, ceili(canvas[axis] / step[axis]) + 1)
		RenderingServer.canvas_set_item_repeat(layer.get_canvas_item(), gap, 2 * copies)
		if item.copies != copies:
			item.copies = copies
			say("Backdrop %s repeats every %s, copies on each side 1 to %d." % [layer.name, step, copies])

# Settings

func _apply_limit() -> void:
	var before: int = Engine.max_fps
	Engine.max_fps = config.get_value(DISPLAY, LIMIT)
	say("Frame rate limit: %d changed to %d (0 is unlimited). VSync mode is %d and can hold it lower." % [before, Engine.max_fps, DisplayServer.window_get_vsync_mode()])

func _hud_choices() -> Array:
	return ASPECTS.keys().filter(func(name: String) -> bool: return name == "Auto" or canvas.y * ASPECTS[name] < canvas.x - 1)

func _limit_choices() -> Array:
	var top: int = 0
	for i: int in DisplayServer.get_screen_count():
		top = maxi(top, roundi(DisplayServer.screen_get_refresh_rate(i)))
	var list: Array = [0]
	for rate: int in RATES:
		if rate < top:
			list.append(rate)
	if top > 0:
		list.append(top)
	return list

# Use both the printed key and its physical position when checking remaps.
func _shortcuts() -> Dictionary:
	var used: Dictionary = {}
	for action: StringName in InputMap.get_actions():
		if str(action).begins_with("ui_"):
			continue
		for event: InputEvent in InputMap.action_get_events(action):
			if event is InputEventKey:
				used[event.keycode] = true
				if event.physical_keycode:
					used[event.physical_keycode] = true
					used[DisplayServer.keyboard_get_keycode_from_physical(event.physical_keycode)] = true
	var held: Key = KEY_NONE
	for option: Key in [KEY_CTRL, KEY_ALT, KEY_SHIFT]:
		if not used.has(option):
			held = option
			break
	var shortcuts: Dictionary = {}
	var alternatives: Array = [KEY_H, KEY_O, KEY_J, KEY_K, KEY_N, KEY_P, KEY_Y, KEY_B]
	var preferred: Dictionary = {HUD: KEY_U, LIMIT: KEY_L, TARGETS: KEY_T}
	for setting: String in preferred:
		var options: Array = [preferred[setting]] + alternatives if held else []
		options.append_array(range(KEY_F1, KEY_F12 + 1))
		for key: Key in options:
			if used.has(key):
				continue
			used[key] = true
			var prefix: String = OS.get_keycode_string(held) + "+" if held else ""
			shortcuts[setting] = {"key": key, "held": held}
			say_change("keys " + setting, "Shortcut for %s is %s%s." % [setting, prefix, OS.get_keycode_string(key)])
			break
		if not shortcuts.has(setting):
			say_change("keys " + setting, "No free shortcut for %s was found." % setting)
	return shortcuts

func _input(event: InputEvent) -> void:
	if not event is InputEventKey or event.echo or not get_window().has_focus():
		return
	if not event.pressed:
		if Global.is_menu_show or Global.is_in_mainmenu or Global.is_pause_menu_open:
			_shortcuts.call_deferred()
		return
	var held: int = int(event.ctrl_pressed) + int(event.alt_pressed) + int(event.shift_pressed) + int(event.meta_pressed)
	if held > 1 or event.meta_pressed or (held == 0 and (event.keycode < KEY_F1 or event.keycode > KEY_F12)):
		return
	var shortcuts: Dictionary = _shortcuts()
	for setting: String in shortcuts:
		var keys: Dictionary = shortcuts[setting]
		var down: bool = {KEY_NONE: held == 0, KEY_CTRL: event.ctrl_pressed, KEY_ALT: event.alt_pressed, KEY_SHIFT: event.shift_pressed}[keys.held]
		if down and event.keycode == keys.key:
			_next(setting)
			get_viewport().set_input_as_handled()
			return

func _next(setting: String) -> void:
	var choices: Array
	match setting:
		HUD: choices = _hud_choices()
		LIMIT: choices = _limit_choices()
		TARGETS: choices = [FULL, ORIGINAL]
	var before: String = _shown(setting)
	config.set_value(DISPLAY, setting, choices[(choices.find(config.get_value(DISPLAY, setting)) + 1) % choices.size()])
	config.save(CONFIG)
	say("Setting %s: %s changed to %s and saved. Choices here: %s." % [setting, before, _shown(setting), choices])
	if setting == HUD:
		_refresh()
	elif setting == LIMIT:
		_apply_limit()
	label.text = "%s: %s" % [setting, _shown(setting)]
	label.visible = true
	label_time = 2.0

func _make_label() -> void:
	var layer: CanvasLayer = CanvasLayer.new()
	layer.layer = 125
	add_child(layer)
	label = Label.new()
	label.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP)
	label.grow_horizontal = Control.GROW_DIRECTION_BOTH
	label.offset_top = 24
	label.add_theme_font_size_override("font_size", 14)
	label.add_theme_constant_override("outline_size", 4)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.visible = false
	layer.add_child(label)
