extends SceneTree

func _initialize() -> void:
	call_deferred("test")

func test() -> void:
	var lab = load("res://scenes/Observatory.tscn").instantiate()
	root.add_child(lab)
	await process_frame
	await RenderingServer.frame_post_draw
	assert(lab.sensor.size == Vector2i(3840,2160))
	assert(lab.state[1] == 3.0)
	assert(lab.ray_at(Vector2(720,405)).distance_to(Vector3.FORWARD)<0.001)
	assert(lab.ray_at(Vector2(1439,405)).x>0.48)
	var args := OS.get_cmdline_user_args()
	if args.size():
		root.get_texture().get_image().save_png(args[0])
	var before: PackedFloat64Array = lab.state.duplicate()
	for mode in 9:
		lab.set_detector(mode)
		assert(before == lab.world.exchange())
		assert(lab.spectrum.band(lab.spectrum.PRESETS[maxi(0,mode-1)]) == maxi(1,mode))
	assert(lab.spectrum.wavelength(0.5) == 550e-9)
	lab.set_detector(5)
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	click.shift_pressed = true
	click.position = Vector2(720,405)
	root.push_input(click,true)
	assert(lab.state[2] == 1.0, "Shift-click did not reach the field")
	click.pressed = false
	root.push_input(click,true)
	lab.emit_at(Vector2(720,405))
	assert(lab.state[4] == 1.0)
	click.position = Vector2(1290,720)
	click.pressed = true
	root.push_input(click,true)
	click.pressed = false
	root.push_input(click,true)
	assert(lab.state.size() == 6, "Clear button did not clear the field")
	lab.toggle_play()
	lab.phase = 0.5
	lab.emit_at(Vector2(720,405),true)
	assert(lab.state[16] == -1.0)
	lab.contours = false
	lab.phase = 0.0
	for mode in 9:
		lab.clear_field()
		lab.wavelength = lab.spectrum.PRESETS[maxi(0,mode-1)]
		lab.set_detector(mode)
		lab.emit_at(Vector2(720,405))
		await RenderingServer.frame_post_draw
		var pixel: Color = lab.sensor.get_texture().get_image().get_pixel(1920,1080)
		assert(pixel.v > 0.3, "No response in mode %d" % mode)
		lab.set_detector(5 if mode != 5 else 1)
		await RenderingServer.frame_post_draw
		var dark: Color = lab.sensor.get_texture().get_image().get_pixel(1920,1080)
		assert(dark.v < 0.15, "Out of band leakage in mode %d" % mode)
	lab.contours = true
	lab.set_detector(5)
	lab.calibrate()
	for i in 10:
		await RenderingServer.frame_post_draw
	var start := Time.get_ticks_usec()
	for i in 30:
		lab.state = lab.world.exchange(0.001)
		lab.refresh()
		await RenderingServer.frame_post_draw
	print("PASS: 4K sensor, ray mapping, detector isolation, presets, +/- pair and release. Mean frame ms: ",(Time.get_ticks_usec()-start)/30000.0)
	quit()
