extends SceneTree

func _initialize() -> void:
	call_deferred("test")

func click(pos: Vector2, shift := false) -> void:
	var event := InputEventMouseButton.new()
	event.button_index = MOUSE_BUTTON_LEFT
	event.shift_pressed = shift
	event.position = pos
	event.pressed = true
	root.push_input(event,true)
	event.pressed = false
	root.push_input(event,true)

func key(code: Key) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.pressed = true
	root.push_input(event,true)
	event.pressed = false
	root.push_input(event,true)

func test() -> void:
	var lab = load("res://scenes/Observatory.tscn").instantiate()
	root.add_child(lab)
	lab.toggle_play()
	await process_frame
	await RenderingServer.frame_post_draw
	var entry: LineEdit = lab.hud.entry
	assert(lab.sensor.size == Vector2i(3840,2160))
	assert(lab.state == PackedFloat64Array([0,0,0,0,0,0]))
	assert(lab.pixel_at(Vector2.ZERO).distance_to(Vector3(-0.018+4.6875e-6,0.010125-4.6875e-6,3.048))<1.0e-7)
	click(Vector2(705,672))
	assert(entry.has_focus())
	var pose: Transform3D = lab.camera.transform
	for k in [KEY_SPACE,KEY_W,KEY_A,KEY_S,KEY_D,KEY_Q,KEY_E,KEY_Z,KEY_X,KEY_R,KEY_P,KEY_BRACKETLEFT,KEY_BRACKETRIGHT]:
		key(k)
		assert(not lab.playing and lab.phase == 0.0 and lab.wavelength == 550e-9 and lab.camera.transform == pose)
	entry.text = "1 planck"
	key(KEY_ENTER)
	assert(not entry.has_focus() and lab.wavelength == lab.Spectrum.MINIMUM and lab.hud.track.value == 0.0 and lab.hud.presets.selected == 0)
	entry.grab_focus()
	entry.text = "1 Gpc"
	lab.refresh()
	assert(entry.text == "1 Gpc")
	key(KEY_ESCAPE)
	assert(not entry.has_focus() and lab.wavelength == lab.Spectrum.MINIMUM)
	entry.grab_focus()
	entry.text = "5.5e-7"
	key(KEY_ENTER)
	assert(lab.wavelength==550e-9 and lab.hud.presets.selected == 4)
	entry.grab_focus()
	entry.text = "bad"
	key(KEY_ENTER)
	assert(lab.wavelength==550e-9 and lab.hud.invalid and not entry.has_focus())
	lab.hud.track.value = 1.0
	assert(lab.wavelength == lab.Spectrum.MAXIMUM and lab.hud.presets.selected == 7)
	lab.hud.presets.item_selected.emit(4)
	assert(lab.wavelength == 550e-9 and lab.hud.track.value == 0.5)
	var centre := Vector2(720,405)
	var side := Vector2(1130,280)
	click(side)
	var source := Vector3(lab.state[6],lab.state[7],lab.state[8])
	assert(source.x>0.9 and source.y>0.2 and abs(source.z)<0.00001)
	assert(lab.injection_at(side).distance_to(source)<1e-6)
	assert(lab.injection_at(Vector2(310,280)).x < -0.9)
	lab.clear_field()
	lab.camera.rotate_y(0.32)
	lab.camera.rotate_object_local(Vector3.BACK,0.17)
	lab.camera.position += Vector3(0.1,0.2,0.1)
	var point: Vector3 = lab.injection_at(side)
	assert(abs(point.dot(lab.camera.basis.z))<0.00001)
	assert((point-lab.camera.position).normalized().distance_to(lab.click_ray(side))<1e-6)
	lab.camera.rotate_y(PI)
	assert((lab.injection_at(side)-lab.camera.position).dot(-lab.camera.basis.z)>0.0499)
	lab.reset_view()
	click(centre,true)
	assert(lab.state[1] == 1.0 and lab.state[12] < -0.99)
	lab.world.exchange(3.0)
	lab.refresh()
	await RenderingServer.frame_post_draw
	var frame: Image = lab.sensor.get_texture().get_image()
	assert(frame.get_pixel(1920,1080).v == 0 and frame.get_pixel(42,28).v == 0)
	lab.world.exchange(0.188)
	lab.refresh()
	await RenderingServer.frame_post_draw
	frame = lab.sensor.get_texture().get_image()
	var peak := 0.0
	var low := 1.0
	for x in range(80,3740,5):
		var g := frame.get_pixel(x,1080).g
		peak = maxf(g,peak)
		low = minf(g,low)
	assert(peak > 0.25 and low < 0.1)
	assert(frame.get_pixel(1920,1080).g > 0.15)
	var args := OS.get_cmdline_user_args()
	if args.size(): root.get_texture().get_image().save_png(args[0])
	lab.camera.rotate_y(0.55)
	lab.refresh()
	await RenderingServer.frame_post_draw
	var tilted: Image = lab.sensor.get_texture().get_image()
	assert(tilted.get_data() != frame.get_data())
	lab.reset_view()
	lab.world.exchange(0.15)
	lab.refresh()
	await RenderingServer.frame_post_draw
	frame = lab.sensor.get_texture().get_image()
	assert(frame.get_pixel(1920,1080).v == 0 and frame.get_pixel(42,28).v == 0)
	click(Vector2(1290,720))
	assert(lab.state == PackedFloat64Array([0,0,0,0,0,0]))
	for mode in 9:
		lab.clear_field()
		lab.wavelength = lab.Spectrum.PRESETS[maxi(0,mode-1)]
		lab.set_detector(mode)
		lab.emit_at(centre)
		lab.world.exchange(3.188)
		lab.refresh()
		var before: PackedFloat64Array = lab.world.exchange()
		await RenderingServer.frame_post_draw
		frame = lab.sensor.get_texture().get_image()
		var max_response := 0.0
		for x in range(1920,2540,13): max_response = maxf(max_response, frame.get_pixel(x,1080).v)
		assert(max_response>0.1, "No response in mode %d" % mode)
		lab.set_detector(1 if mode==5 else 5)
		await RenderingServer.frame_post_draw
		assert(lab.sensor.get_texture().get_image().get_pixel(1920,1080).v == 0.0)
		assert(lab.world.exchange()==before)
	lab.clear_field()
	lab.set_detector(5)
	lab.wavelength = 550e-9
	lab.emit_at(centre)
	lab.emit_at(centre)
	lab.world.exchange(1.0)
	lab.refresh()
	assert(lab.state[1]==1 and lab.state[2]==1 and lab.state[4]==0)
	assert(lab.state[18]==1 and abs(lab.state[13]/550e-9-1.0)<1e-10)
	await RenderingServer.frame_post_draw
	assert(lab.sensor.get_texture().get_image().get_pixel(1920,1080).v == 0.0)
	lab.world.exchange(lab.state[19])
	lab.refresh()
	await RenderingServer.frame_post_draw
	frame = lab.sensor.get_texture().get_image()
	assert(lab.status=="RECOIL AT SENSOR" and lab.state[2]==1 and lab.state[4]==0)
	assert(frame.get_pixel(1920,1080).g>0.45)
	if args.size()>1: root.get_texture().get_image().save_png(args[1])
	lab.world.exchange(0.2)
	lab.refresh()
	await RenderingServer.frame_post_draw
	assert(lab.sensor.get_texture().get_image().get_pixel(1920,1080).v == 0.0)
	lab.emit_at(centre)
	# The original recoil has cleared the sensor. Only the trigger and two parents remain.
	assert(lab.state[1]==3 and lab.state[2]==0 and lab.state[4]==1 and lab.state[5]==1)
	lab.world.exchange(0.5)
	lab.refresh()
	assert(lab.state[2]==1 and lab.state[3]==2 and lab.state[4]==1)
	assert(lab.world.exchange(-2.0)[5]==0.0)
	lab.clear_field()
	lab.emit_at(centre)
	lab.phase = 0.5
	lab.emit_at(centre)
	lab.world.exchange(3.188)
	lab.refresh()
	assert(lab.state[1]==2 and lab.state[2]==0)
	await RenderingServer.frame_post_draw
	frame = lab.sensor.get_texture().get_image()
	assert(frame.get_pixel(1920,1080).v < 0.005 and frame.get_pixel(718,460).v < 0.005)
	lab.clear_field()
	lab.toggle_play()
	await process_frame
	assert(lab.state == PackedFloat64Array([0,0,0,0,0,0]))
	lab.phase = 0.0
	click(centre)
	var start := Time.get_ticks_msec()
	var seen := false
	while lab.state[1]>0:
		await RenderingServer.frame_post_draw
		assert(Time.get_ticks_msec()-start<15000)
		assert(lab.state[1]+lab.state[5]==1.0 and lab.state[2]==0.0 and lab.state[4]==0.0)
		if lab.state[0]>3.16 and lab.state[0]<3.22 and not seen:
			frame = lab.sensor.get_texture().get_image()
			for x in range(1900,2350,17):
				if frame.get_pixel(x,1080).g>0.25: seen = true
	assert(seen and lab.state[5]==1.0 and lab.state[0]>=3.348)
	await RenderingServer.frame_post_draw
	assert(lab.sensor.get_texture().get_image().get_pixel(1920,1080).v==0.0)
	print("PASS: focus, input, single live click, 4K arrival/departure, tilt, nine bands, dark cell and reset")
	quit()
