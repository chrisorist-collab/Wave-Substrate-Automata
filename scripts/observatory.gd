extends Control

const Spectrum = preload("res://scripts/spectrum.gd")
const HUD = preload("res://scripts/hud.gd")
const SENSOR := Vector2i(3840, 2160)
const DISPLAY := Vector2(1440, 810)
const PITCH := 0.000009375
const FOCAL_LENGTH := 0.032
const MIN_DEPTH := 0.05
const SPEED := 0.7 # metres of light travel per wall second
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
var playing := true
var looking := false
var saved_cursor := Vector2.ZERO
var texture: ImageTexture
var row_count := 0
var image: Image
var was_dark := false
var status := "DARK"
var velocity := Vector3.ZERO

func _ready() -> void:
	mouse_filter = MOUSE_FILTER_IGNORE
	assert(world != null, "Import project.godot in the editor first to register wave.gdextension")
	sensor.size = SENSOR
	sensor.disable_3d = true
	sensor.render_target_update_mode = SubViewport.UPDATE_ONCE
	add_child(sensor)
	sensor.add_child(camera)
	reset_view()
	var film := ColorRect.new()
	film.size = Vector2(SENSOR)
	optical.shader = preload("res://shaders/sensor.gdshader")
	film.material = optical
	sensor.add_child(film)
	var monitor := TextureRect.new()
	monitor.texture = sensor.get_texture()
	var presentation := ShaderMaterial.new()
	presentation.shader = preload("res://shaders/present.gdshader")
	monitor.material = presentation
	monitor.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	monitor.size = DISPLAY
	monitor.mouse_filter = MOUSE_FILTER_IGNORE
	add_child(monitor)
	add_child(hud)
	hud.setup(self)
	clear_field()

func reset_view() -> void:
	camera.keep_aspect = Camera3D.KEEP_HEIGHT
	camera.fov = rad_to_deg(2.0*atan(0.02025/(2.0*FOCAL_LENGTH)))
	camera.transform = Transform3D(Basis.IDENTITY, Vector3(0,0,3.048))
	velocity = Vector3.ZERO

func clear_field() -> void:
	world.exchange(-1.0)
	refresh()

func pixel_at(pos: Vector2) -> Vector3:
	var pixel := (pos * Vector2(SENSOR) / DISPLAY).floor() + Vector2(0.5,0.5)
	var offset := (pixel - Vector2(SENSOR)*0.5)*PITCH
	return camera.transform * Vector3(offset.x,-offset.y,0.0)

func click_ray(pos: Vector2) -> Vector3:
	var pixel := (pos * Vector2(SENSOR) / DISPLAY).floor() + Vector2(0.5,0.5)
	var offset := (pixel - Vector2(SENSOR)*0.5)*PITCH
	return (camera.basis*Vector3(offset.x,-offset.y,-FOCAL_LENGTH)).normalized()

func injection_at(pos: Vector2) -> Vector3:
	var forward := -camera.basis.z
	var ray := click_ray(pos)
	var depth := -camera.position.dot(forward)
	if depth <= 0.0: depth = MIN_DEPTH
	return camera.position + ray*(depth / ray.dot(forward))

func emit_at(pos: Vector2) -> void:
	var d := click_ray(pos)
	var x := injection_at(pos)
	world.exchange(wavelength,d.x,d.y,d.z,phase,x.x,x.y,x.z)
	refresh()

func set_detector(index: int) -> void:
	detector = index
	refresh()

func toggle_play() -> void:
	playing = not playing
	velocity = Vector3.ZERO
	refresh()

func refresh(travel := 0.0) -> void:
	var eye := camera.position
	# Restore the exact initial decimal standoff at the binary64 boundary.
	var z := 3.048 if eye.z == Vector3(0,0,3.048).z else eye.z
	if travel <= 0.0:
		state = world.exchange(eye.x,eye.y,z)
	elif world.has_method("observe"):
		state = world.observe(travel,eye.x,eye.y,z)
	else:
		state = world.exchange(travel,eye.x,eye.y,z)
	var cells: Array[int] = []
	var rows: Array[int] = []
	var last_cell := -1.0
	var remaining := INF
	var crossing := false
	var metric_crossing := false
	# Outside the sensor's circumscribed disk no pixel can intersect this shell.
	# Keep cells as metric records even when their original wavelengths are hidden.
	var responses := {}
	for i in range(6,state.size(),14):
		if state[i+10] != 0.0:
			if state[i+11] != last_cell: cells.push_back(i)
			last_cell = state[i+11]
			continue
		var width := state[i+3]
		var lag := state[i+13]
		if lag > width: remaining = minf(remaining,lag-width)
		if absf(lag) > width+0.021+0.018*state[2]: continue
		var direction := (eye-Vector3(state[i],state[i+1],state[i+2])).normalized()
		var rate := absf(1.0-direction.dot(velocity))
		var observed := state[i+7]/maxf(rate,1e-30)
		var rgb: Vector3 = spectrum.response(observed,detector)
		if rgb == Vector3.ZERO: continue
		if absf(lag) < width:
			crossing = true
			if state[i+12] == 1.0: metric_crossing = true
		rows.push_back(i)
		responses[i] = rgb
	status = "DARK"
	if metric_crossing: status = "RECOIL AT SENSOR"
	elif crossing: status = "PULSE AT SENSOR"
	elif is_finite(remaining): status = "ARRIVAL   %.3f ns" % (remaining/0.299792458)
	elif state[2] > 0: status = "CELL STORED"
	# No light means a zero texture. Clear on transition, then reuse it
	# until a packet actually reaches the detector.
	if rows.is_empty() and was_dark:
		hud.sync()
		return
	was_dark = rows.is_empty()
	sensor.render_target_update_mode = SubViewport.UPDATE_ONCE
	rows.sort_custom(func(a,b): return state[a+7] < state[b+7])
	var all_rows: Array[int] = cells + rows
	if image == null or image.get_height() != maxi(1,all_rows.size()):
		image = Image.create(4,maxi(all_rows.size(),1),false,Image.FORMAT_RGBAF)
	var common := rows.size()>1
	var first := rows[0] if not rows.is_empty() else 0
	for j in all_rows.size():
		var i := all_rows[j]
		image.set_pixel(0,j,Color(state[i],state[i+1],state[i+2],state[i+3]))
		if j < cells.size():
			image.set_pixel(3,j,Color(0.0,0.0,state[i+12],0.0))
			continue
		common = common and state[i]==state[first] and state[i+1]==state[first+1] and state[i+2]==state[first+2]
		var w := state[i+7]
		var rgb: Vector3 = responses[i]
		var last := j+1 == all_rows.size() or state[all_rows[j+1]+7] != w
		image.set_pixel(1,j,Color(state[i+4],state[i+5],state[i+6],w))
		image.set_pixel(2,j,Color(rgb.x,rgb.y,rgb.z,state[i+8]))
		image.set_pixel(3,j,Color(state[i+9],float(last),state[i+12],state[i+13]))
	if texture == null or all_rows.size() != row_count:
		texture = ImageTexture.create_from_image(image)
		optical.set_shader_parameter("records",texture)
	else:
		texture.update(image)
	row_count = all_rows.size()
	optical.set_shader_parameter("count",row_count)
	optical.set_shader_parameter("shared_origin",common)
	optical.set_shader_parameter("cell_count",cells.size())
	optical.set_shader_parameter("detector",detector)
	optical.set_shader_parameter("eye",eye)
	optical.set_shader_parameter("frame",camera.basis)
	hud.sync()

func _process(dt: float) -> void:
	var move := Vector3.ZERO
	var roll := 0
	if not hud.entry.has_focus():
		move = Vector3(int(Input.is_key_pressed(KEY_D))-int(Input.is_key_pressed(KEY_A)),
			int(Input.is_key_pressed(KEY_E))-int(Input.is_key_pressed(KEY_Q)),
			int(Input.is_key_pressed(KEY_S))-int(Input.is_key_pressed(KEY_W)))
		roll = int(Input.is_key_pressed(KEY_Z))-int(Input.is_key_pressed(KEY_X))
	if roll: camera.rotate_object_local(Vector3.BACK, roll*dt)
	var last_velocity := velocity
	velocity = Vector3.ZERO
	if move:
		var step := move.normalized()*dt*(1.4 if Input.is_key_pressed(KEY_SHIFT) else 0.35)
		camera.translate_object_local(step)
		if playing and dt > 0.0: velocity = camera.basis*step/(dt*SPEED)
	var running: bool = playing and state[1]>0
	if running or move or roll or looking or last_velocity != velocity:
		refresh(dt*SPEED if running else 0.0)

func _input(e: InputEvent) -> void:
	if hud.entry.has_focus() and e is InputEventKey:
		if e.pressed and e.keycode in [KEY_ENTER,KEY_KP_ENTER,KEY_ESCAPE]:
			hud.finish_entry(e.keycode != KEY_ESCAPE)
			get_viewport().set_input_as_handled()
		return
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
		if hud.entry.has_focus(): hud.finish_entry(true)
		if e.button_index == MOUSE_BUTTON_RIGHT:
			saved_cursor = e.position
			looking = true
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
		elif e.button_index == MOUSE_BUTTON_LEFT:
			emit_at(e.position)
	if hud.entry.has_focus(): return
	if e is InputEventKey and e.pressed and not e.echo:
		match e.keycode:
			KEY_SPACE: toggle_play()
			KEY_R: reset_view(); refresh()
			KEY_C: clear_field()
			KEY_H: hud.visible = not hud.visible
			KEY_F12:
				var path := "user://sensor_%d.png" % Time.get_ticks_msec()
				var result := sensor.get_texture().get_image().save_png(path)
				if result == OK: print("Saved ", ProjectSettings.globalize_path(path))
				else: push_error("Sensor capture failed")
			KEY_P: phase = 0.5 - phase; hud.sync()
			KEY_BRACKETLEFT, KEY_BRACKETRIGHT:
				wavelength = clampf(wavelength + (1e-9 if e.keycode == KEY_BRACKETRIGHT else -1e-9), Spectrum.MINIMUM, Spectrum.MAXIMUM)
				hud.sync()
