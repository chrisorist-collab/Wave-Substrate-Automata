extends SceneTree

# Replay provides identical simultaneous crossings even on the older DLL.
class Replay:
	var state := PackedFloat64Array()
	var travel := 0.0
	func _init():
		state.resize(6+14*100)
		state[1]=100
		for i in 100:
			var j := 6+i*14
			state[j+3] = 0.14
			var axis := Vector3(0.005*sin(i),0.003*cos(i),1.0).normalized()
			state[j+4] = axis.x
			state[j+5] = axis.y
			state[j+6] = axis.z
			state[j+7] = (410.0+3.0*i)*1e-9
			state[j+8] = 0.026
			state[j+11] = i+1
	func exchange(x: float,y := NAN,z := NAN,eye_z := NAN) -> PackedFloat64Array:
		if not is_nan(eye_z):
			travel+=x
			state[0]=travel
		if is_nan(y):
			travel+=x
			state[0]=travel
		else:
			for i in 100:
				var j := 6+i*14
				var lag := (i-49.5)*0.0025+0.003*sin(travel*12.0)
				state[j+9]=fposmod(lag/state[j+7],1.0)
				state[j+13]=lag
		return state

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var lab=load("res://scenes/Observatory.tscn").instantiate()
	root.add_child(lab)
	lab.set_process(false)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps=0
	var args := OS.get_cmdline_user_args()
	var mode := args[0] if args.size() else "replay"
	var count := int(args[1]) if args.size()>1 else 180
	var start := Time.get_ticks_usec()
	if mode=="replay":
		lab.world=Replay.new()
	elif mode in ["stream","overlap"]:
		# Keep the whole 100-pulse train in flight during population and timing.
		lab.camera.position = Vector3(0,0,60)
		for i in 100:
			lab.world.exchange(550e-9,0.0,0.0,1.0,0.0)
			lab.world.exchange(0.07 if mode=="overlap" else 0.30,0.0,0.0,60.0)
	elif mode=="crossing":
		for i in 100:
			var axis := Vector3(0.005*sin(i),0.003*cos(i),1.0).normalized()
			lab.world.exchange((410.0+i*3.0)*1e-9,axis.x,axis.y,axis.z,0.0,0.026)
			lab.world.exchange(0.0025)
		lab.world.exchange(3.188-0.12625-0.003)
	print(mode," setup ms ",(Time.get_ticks_usec()-start)/1000.0)
	lab.refresh()
	var dt := 0.006/(count+30) if mode=="crossing" else 0.7/60.0
	var times: Array[float]=[]
	var cpu: Array[float]=[]
	var last := Time.get_ticks_usec()
	for i in count+30:
		start = Time.get_ticks_usec()
		lab._process(dt/0.7)
		var work := Time.get_ticks_usec()-start
		await RenderingServer.frame_post_draw
		var now := Time.get_ticks_usec()
		if i>=30:
			times.append((now-last)/1000.0)
			cpu.append(work/1000.0)
		last=now
		assert(lab.state[1]==100.0)
		if mode in ["replay","crossing"]: assert(lab.row_count==100)
	times.sort()
	cpu.sort()
	var mean: float = times.reduce(func(a,b):return a+b,0.0)/count
	print(mode," n=",count," fps=",snappedf(1000.0/mean,0.1)," mean_ms=",snappedf(mean,0.001)," p95_ms=",times[int(count*0.95)]," p99_ms=",times[int(count*0.99)]," cpu_p95_ms=",cpu[int(count*0.95)])
	if args.size()>2: lab.sensor.get_texture().get_image().save_png(args[2])
	quit()
