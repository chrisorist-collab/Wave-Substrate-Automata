extends Control

const Spectrum = preload("res://scripts/spectrum.gd")
const MINT := Color("65eacf")
const INK := Color("e9f2fa")
const MUTED := Color("90a6bb")
const HAIR := Color("26394c")
const SURFACE := Color("0d1826")
const WIDTH := 1440
var lab
var detector := OptionButton.new()
var presets := OptionButton.new()
var toggle := Button.new()
var clear := Button.new()
var polarity := Button.new()
var track := HSlider.new()
var font := SystemFont.new()
var mono := SystemFont.new()

func box(color: Color, radius := 7, border := HAIR) -> StyleBoxFlat:
	var s := StyleBoxFlat.new()
	s.bg_color = color
	s.set_corner_radius_all(radius)
	s.border_color = border
	s.set_border_width_all(1)
	s.content_margin_left = 14
	s.content_margin_right = 12
	return s

func decorate(button: Button, rect: Rect2, label: String, tip: String) -> void:
	add_child(button)
	button.position = rect.position
	button.size = rect.size
	button.text = label
	button.tooltip_text = tip
	button.focus_mode = FOCUS_NONE
	button.add_theme_stylebox_override("normal",box(Color("142336")))
	button.add_theme_stylebox_override("hover",box(Color("203751"),7,MINT))
	button.add_theme_stylebox_override("pressed",box(Color("20424a"),7,MINT))
	button.add_theme_color_override("font_color",INK)
	button.add_theme_font_override("font",font)
	button.add_theme_font_size_override("font_size",16)
	if button is OptionButton:
		button.fit_to_longest_item = false
		var menu: PopupMenu = button.get_popup()
		menu.add_theme_font_override("font",font)
		menu.add_theme_font_size_override("font_size",16)
		menu.add_theme_constant_override("v_separation",12)
		menu.add_theme_stylebox_override("panel",box(SURFACE))

func setup(parent) -> void:
	lab = parent
	size = Vector2(1440,810)
	mouse_filter = MOUSE_FILTER_IGNORE
	font.font_names = ["Segoe UI","Noto Sans"]
	font.font_weight = 550
	mono.font_names = ["Consolas","DejaVu Sans Mono"]
	var shield := Control.new()
	add_child(shield)
	shield.position = Vector2(40,642)
	shield.size = Vector2(1360,128)
	var header := Control.new()
	add_child(header)
	header.size = Vector2(1440,82)
	decorate(detector,Rect2(68,698,238,44),"","Change spectral response without changing the field")
	for label in Spectrum.NAMES: detector.add_item(label)
	detector.select(5)
	detector.item_selected.connect(lab.set_detector)
	decorate(presets,Rect2(368,698,214,44),"","Set the emitter to a reference wavelength")
	for label in Spectrum.NAMES.slice(1): presets.add_item(label)
	presets.select(4)
	presets.item_selected.connect(func(i): lab.wavelength = Spectrum.PRESETS[i]; sync())
	add_child(track)
	track.position = Vector2(614,696)
	track.size = Vector2(394,28)
	track.min_value = 0.0
	track.max_value = 1.0
	track.step = 0.000001
	track.focus_mode = FOCUS_NONE
	track.tooltip_text = "Split logarithmic scale   •   [ and ] for 1 nm steps"
	track.add_theme_stylebox_override("slider",box(HAIR,3))
	track.add_theme_stylebox_override("grabber_area",box(MINT,3,MINT))
	track.add_theme_stylebox_override("grabber_area_highlight",box(MINT,3,MINT))
	track.value_changed.connect(func(u): lab.wavelength = Spectrum.wavelength(u); sync())
	decorate(polarity,Rect2(1042,698,126,44),"","Initial carrier phase   •   P")
	polarity.pressed.connect(func(): lab.phase = 0.5 - lab.phase; sync())
	decorate(clear,Rect2(1224,698,146,44),"Clear field","Remove all packets and cells   •   C")
	clear.pressed.connect(lab.clear_field)
	decorate(toggle,Rect2(1254,19,146,44),"","Run or hold the simulation   •   Space")
	toggle.pressed.connect(lab.toggle_play)
	toggle.add_theme_stylebox_override("normal",box(MINT,7,MINT))
	toggle.add_theme_color_override("font_color",Color("051c22"))

func sync() -> void:
	presets.select(Spectrum.band(lab.wavelength)-1)
	track.set_value_no_signal(Spectrum.position_of(lab.wavelength))
	toggle.text = "Pause" if lab.playing else "Run field"
	polarity.text = "+   Crest" if lab.phase == 0.0 else "−   Trough"
	queue_redraw()

func label(pos: Vector2, value: String, pixels := 14, color := INK, code := false, align := HORIZONTAL_ALIGNMENT_LEFT, width := -1.0) -> void:
	draw_string(mono if code else font, pos, value, align, width, pixels, color)

func _draw() -> void:
	if lab == null or lab.state.is_empty(): return
	var s: PackedFloat64Array = lab.state
	draw_rect(Rect2(0,0,1440,81),Color("091320"))
	draw_line(Vector2(0,81),Vector2(1440,81),HAIR)
	for j in 3:
		draw_arc(Vector2(62,41),9+6*j,-2.6+j*.51,2.5+j*.51,50,MINT,1.8,true)
	label(Vector2(101,49),"Wave Substrate",24)
	draw_line(Vector2(300,25),Vector2(300,57),HAIR)
	label(Vector2(326,47),"FIELD OBSERVATORY",15,MUTED,true)
	for item in [[684,"PACKETS",str(int(s[1]))],[811,"CELLS",str(int(s[2]))],[916,"RELEASES",str(int(s[4]))],[1056,"TIME","%.3f ns" % (s[0]/0.299792458)]]:
		label(Vector2(item[0],32),item[1],13,MUTED,true)
		label(Vector2(item[0],58),item[2],19,INK,true)
	for x in [40,1400]:
		for y in [110,618]:
			draw_line(Vector2(x,y), Vector2(x + (18 if x == 40 else -18),y),MUTED)
			draw_line(Vector2(x,y), Vector2(x,y + (18 if y == 110 else -18)),MUTED)
	draw_circle(Vector2(66,137),4,MINT if lab.playing else Color("ffc477"))
	label(Vector2(82,142),"CALIBRATION  /  FIRST SHOT RESETS" if lab.calibration else ("LIVE" if lab.playing else "PAUSED"),14,INK,true)
	label(Vector2(62,165),"3840 × 2160    32 mm    fov  %.1f°" % lab.camera.fov,14,MUTED,true)
	label(Vector2(1030,142),"XYZ   %+.2f   %+.2f   %+.2f m" % [lab.camera.position.x,lab.camera.position.y,lab.camera.position.z],14,MUTED,true,HORIZONTAL_ALIGNMENT_RIGHT,344)
	label(Vector2(1030,165),"V   CONTOURS  " + ("ON" if lab.contours else "OFF"),14,MUTED,true,HORIZONTAL_ALIGNMENT_RIGHT,344)
	if not lab.camera.is_position_behind(Vector3.ZERO) and lab.camera.position.length()>0.001:
		var p: Vector2 = lab.camera.unproject_position(Vector3.ZERO) * 0.375
		if Rect2(40,110,1360,508).has_point(p):
			for d in [Vector2.RIGHT,Vector2.UP,Vector2.LEFT,Vector2.DOWN]:
				draw_line(p+d*6.0,p+d*15.0,Color(1,1,1,.76),1.2,true)
			draw_circle(p,2,INK)
	label(Vector2(60,600),"Click   Emit       Shift + click   Pair       RMB   Look       WASD   Move       Q / E   Lift       Z / X   Roll       R   Home       Space   Run / hold",15,MUTED,false,HORIZONTAL_ALIGNMENT_CENTER,1320)
	draw_style_box(box(SURFACE,16),Rect2(40,642,1360,128))
	for x in [337,1197]: draw_line(Vector2(x,666),Vector2(x,746),HAIR)
	label(Vector2(68,681),"01  DETECTOR SPECTRUM",14,MINT,true)
	label(Vector2(368,681),"02  EMITTER WAVELENGTH",14,MINT,true)
	label(Vector2(614,681),Spectrum.format_wave(lab.wavelength),18,INK,true)
	label(Vector2(614,743),"Planck",13,MUTED,true)
	label(Vector2(784,743),"550 nm",13,INK,true)
	label(Vector2(953,743),"Horizon",13,MUTED,true)
	label(Vector2(1042,681),"PHASE",14,MUTED,true)
	label(Vector2(1224,681),"SCENE",14,MUTED,true)
	label(Vector2(42,796),"K   Calibration     H   Hide HUD     [ ]   ±1 nm",13,MUTED,true)
	label(Vector2(850,796),"OPEN SPACE     /     36 × 20.25 mm     /     9.375 µm pitch",13,MUTED,true,HORIZONTAL_ALIGNMENT_RIGHT,546)
