extends Control

const Spectrum = preload("res://scripts/spectrum.gd")
const HUD = preload("res://scripts/hud.gd")
const SENSOR := Vector2i(3840, 2160)
const DISPLAY := Vector2(1440, 810)
const SPEED := 0.35 # metres of light travel per wall second
var world = ClassDB.instantiate("WaveWorld")
var spectrum = Spectrum.new()
var sensor := SubViewport.new()
var camera := Camera3D.new()
var optical := ShaderMaterial.new()
var hud := HUD.new()
var state := PackedFloat64Array()
var detector := 5
var wavelength := Spectrum.GREEN
var phase := 0.0
var contours := true
var playing := false
var calibration := true
var looking := false
var saved_cursor := Vector2.ZERO
var texture: ImageTexture
var row_count := 0

func _ready() -> void:
	mouse_filter = MOUSE_FILTER_IGNORE
	assert(world != null, "Import project.godot in the editor first to register wave.gdextension")
	sensor.size = SENSOR
	sensor.disable_3d = true
	sensor.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(sensor)
	sensor.add_child(camera)
	camera.fov = rad_to_deg(2.0 * atan(20.25 / 64.0))
	camera.keep_aspect = Camera3D.KEEP_HEIGHT
	camera.current = true
	reset_view()
	var film := ColorRect.new()
	film.size = Vector2(SENSOR)
	optical.shader = preload("res://shaders/sensor.gdshader")
	film.material = optical
	sensor.add_child(film)
	var monitor := TextureRect.new()
	monitor.texture = sensor.get_texture()
	monitor.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	monitor.size = DISPLAY
	monitor.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(monitor)
	add_child(hud)
	hud.setup(self)
	calibrate()

func reset_view() -> void:
	camera.transform = Transform3D(Basis.IDENTITY, Vector3(0,0,3.048))

func calibrate() -> void:
	world.exchange(-1.0)
	world.exchange(596e-9,-0.74,0.055,-1.0,0.0)
	world.exchange(0.77)
	world.exchange(488e-9,1.12,0.19,-1.0,0.0)
	world.exchange(0.82)
	world.exchange(550e-9,0.0,0.27,-1.0,0.0)
	state = world.exchange(0.38)
	calibration = true
	playing = false
	reset_view()
	refresh()

func clear_field() -> void:
	state = world.exchange(-1.0)
	calibration = false
	refresh()

func emit_at(pos: Vector2, pair: bool = false) -> void:
	if calibration:
		clear_field()
		playing = true
	var d := ray_at(pos)
	for i in range(2 if pair else 1):
		state = world.exchange(wavelength, d.x, d.y, d.z, phase)
	refresh()

func ray_at(pos: Vector2) -> Vector3:
	var pixel := (pos * Vector2(SENSOR) / DISPLAY).floor() + Vector2(0.5,0.5)
	return camera.project_ray_normal(pixel)

func set_detector(index: int) -> void:
	detector = index
	refresh()

func toggle_play() -> void:
	calibration = false
	playing = not playing
	hud.sync()

func refresh() -> void:
	var rows: Array[int] = []
	for i in range(6,state.size(),14):
		rows.push_back(i)
	rows.sort_custom(func(a,b):
		var forward := -camera.basis.z
		return forward.dot(Vector3(state[a],state[a+1],state[a+2])) < forward.dot(Vector3(state[b],state[b+1],state[b+2])))
	var image := Image.create(4, maxi(rows.size(),1), false, Image.FORMAT_RGBAF)
	var last_cell := -1.0
	for j in rows.size():
		var i := rows[j]
		var w := state[i+7]
		var rgb: Vector3 = spectrum.response(w,detector)
		image.set_pixel(0,j,Color(state[i],state[i+1],state[i+2],state[i+3]))
		image.set_pixel(1,j,Color(state[i+4],state[i+5],state[i+6],log(w)/log(10.0)))
		image.set_pixel(2,j,Color(rgb.x,rgb.y,rgb.z,state[i+8]))
		var metric := 0.0 if last_cell == state[i+11] else state[i+12]
		image.set_pixel(3,j,Color(state[i+9],state[i+10],metric,state[i+13]))
		last_cell = state[i+11]
	if texture == null or rows.size() != row_count:
		texture = ImageTexture.create_from_image(image)
		optical.set_shader_parameter("records",texture)
	else:
		texture.update(image)
	row_count = rows.size()
	optical.set_shader_parameter("count",row_count)
	optical.set_shader_parameter("detector",detector)
	optical.set_shader_parameter("contours",contours)
	optical.set_shader_parameter("eye",camera.position)
	optical.set_shader_parameter("frame",camera.basis)
	hud.sync()

func _process(dt: float) -> void:
	var move := Vector3(int(Input.is_key_pressed(KEY_D))-int(Input.is_key_pressed(KEY_A)),
		int(Input.is_key_pressed(KEY_E))-int(Input.is_key_pressed(KEY_Q)),
		int(Input.is_key_pressed(KEY_S))-int(Input.is_key_pressed(KEY_W)))
	var roll := int(Input.is_key_pressed(KEY_Z))-int(Input.is_key_pressed(KEY_X))
	if roll:
		camera.rotate_object_local(Vector3.BACK, roll*dt)
	if move:
		camera.translate_object_local(move.normalized()*dt*(4.0 if Input.is_key_pressed(KEY_SHIFT) else 1.2))
	if playing:
		state = world.exchange(dt*SPEED)
	if playing or move or roll or looking:
		refresh()

func _input(e: InputEvent) -> void:
	if looking and e is InputEventMouseMotion:
		camera.rotate_object_local(Vector3.UP,-e.relative.x*0.003)
		camera.rotate_object_local(Vector3.RIGHT,-e.relative.y*0.003)
		camera.basis = camera.basis.orthonormalized()
	if looking and ((e is InputEventMouseButton and e.button_index == MOUSE_BUTTON_RIGHT and not e.pressed) or e.is_action_pressed("ui_cancel")):
		looking = false
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		get_viewport().warp_mouse(saved_cursor)

func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventMouseButton and e.pressed and not looking:
		if e.button_index == MOUSE_BUTTON_RIGHT:
			saved_cursor = e.position
			looking = true
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		elif e.button_index == MOUSE_BUTTON_LEFT:
			emit_at(e.position,e.shift_pressed)
	if e is InputEventKey and e.pressed and not e.echo:
		match e.keycode:
			KEY_SPACE: toggle_play()
			KEY_R: reset_view(); refresh()
			KEY_C: clear_field()
			KEY_K: calibrate()
			KEY_H: hud.visible = not hud.visible
			KEY_F12:
				var path := "user://sensor_%d.png" % Time.get_ticks_msec()
				var result := sensor.get_texture().get_image().save_png(path)
				if result == OK: print("Saved ", ProjectSettings.globalize_path(path))
				else: push_error("Sensor capture failed")
			KEY_P: phase = 0.5 - phase; hud.sync()
			KEY_V: contours = not contours; refresh()
			KEY_BRACKETLEFT, KEY_BRACKETRIGHT:
				wavelength = clampf(wavelength + (1e-9 if e.keycode == KEY_BRACKETRIGHT else -1e-9), Spectrum.MINIMUM, Spectrum.MAXIMUM)
				hud.sync()
