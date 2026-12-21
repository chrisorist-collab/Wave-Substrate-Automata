extends SceneTree

func _initialize() -> void:
	var w = ClassDB.instantiate("WaveWorld")
	assert(w != null)
	var first: PackedFloat64Array = w.exchange(5.5e-7, 0.0, 0.0, -1.0, 0.0)
	assert(first.size() == 20 and first[1] == 1.0 and first[13] == 5.5e-7)
	var both: PackedFloat64Array = w.exchange(5.5e-7, 0.0, 0.0, -1.0, 0.0)
	assert(both[1] == 0.0 and both[2] == 1.0)
	var hit: PackedFloat64Array = w.exchange(1.616e-35, 0.0, 0.0, -1.0, 0.0)
	assert(hit[4] == 1.0 and hit.size() == 48)
	assert(w.exchange(0.3)[3] == 2.0)
	assert(w.exchange(-1.0).size() == 6)
	print("PASS: GDExtension load, packet encoding and lifecycle")
	quit()
