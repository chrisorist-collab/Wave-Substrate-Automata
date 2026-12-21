extends SceneTree

const Spectrum = preload("res://scripts/spectrum.gd")

func _initialize() -> void:
	var cases := {"1.616e-35":1.616e-35, "5.5e-7":5.5e-7, "1e26":1e26,
		"550 nm":550e-9, "1m":1.0, "2um":2e-6, "2 µm":2e-6, "1 mm":1e-3,
		"1 cm":1e-2, "1km":1000.0, "1pm":1e-12, "1fm":1e-15, "1am":1e-18,
		"1 planck":1.616e-35, "1ly":9.4607304725808e15, "1 pc":3.0856775814913673e16,
		"2 Gpc":6.171355162982735e25,"8.8e26 m":8.8e26}
	for key in cases:
		var n := Spectrum.parse_wave(key)
		assert(is_finite(n) and abs(n/cases[key]-1.0)<1e-14,key)
	for bad in ["", "0", "NaN","1e999", "1e-90", "9e26", "-10", "1 kpc", "5.6.7 nm"]:
		assert(is_nan(Spectrum.parse_wave(bad)),bad)
	var w = ClassDB.instantiate("WaveWorld")
	var first: PackedFloat64Array = w.exchange(550e-9,0.0,0.0,1.0,0.0)
	assert(first.size()==20 and first[1]==1.0)
	var snap: PackedFloat64Array = w.exchange(0.0,0.0,3.048)
	assert(abs(snap[19]-3.188)<1e-14)
	w.exchange(550e-9,0.0,0.0,1.0,0.0)
	assert(w.exchange(1.0)[2]==1.0)
	w.exchange(1.616e-35,0.0,0.0,1.0,0.0)
	var hit: PackedFloat64Array = w.exchange(10.0)
	assert(hit[2]==1 and hit[3]==2 and hit[4]==1)
	var ledger: PackedFloat64Array = w.exchange(-2.0)
	# Both recoils have cleared the detector and are now escaped energy.
	assert(hit[1]==0 and ledger[0]==3.0 and ledger[2]>0.0 and ledger[3]==0.0)
	assert(ledger[4]>0.0 and ledger[5]==0.0)
	w.exchange(-1.0)
	var offset: PackedFloat64Array = w.exchange(550e-9,0.0,0.0,-1.0,0.0,0.43,-0.1,2.1)
	assert(offset[6]==0.43 and offset[7]==-0.1 and offset[8]==2.1)
	assert(w.exchange(-1.0)==PackedFloat64Array([0,0,0,0,0,0]))
	print("PASS: SI parser, observer snapshot, external release and reset")
	quit()
