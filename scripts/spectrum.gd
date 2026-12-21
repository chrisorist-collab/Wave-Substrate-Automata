extends RefCounted

const MINIMUM := 1.616e-35
const GREEN := 550e-9
const MAXIMUM := 8.8e26
const NAMES := ["Full spectrum", "Planck", "Gamma ray", "X-ray", "Ultraviolet", "Visible light", "Infrared", "Microwave / Radio", "Cosmological"]
const EDGES := [MINIMUM, 1.0e-20, 1.0e-11, 1.0e-8, 380e-9, 750e-9, 1.0e-3, 1.0e5, MAXIMUM]
const PRESETS := [MINIMUM, 1.0e-15, 1.0e-10, 250e-9, GREEN, 1.0e-5, 0.12, MAXIMUM]
var xyz: Array[Vector3] = []

func _init() -> void:
	var f := FileAccess.open("res://data/cie1931.txt", FileAccess.READ)
	for nm in range(380, 751):
		var row := f.get_csv_line()
		assert(int(row[0]) == nm)
		xyz.push_back(Vector3(float(row[1]), float(row[2]), float(row[3])))

static func wavelength(u: float) -> float:
	if u == 0.5: return GREEN
	if u <= 0.0: return MINIMUM
	if u >= 1.0: return MAXIMUM
	return GREEN * pow(MINIMUM / GREEN, 1.0 - u * 2.0) if u < 0.5 else GREEN * pow(MAXIMUM / GREEN, u * 2.0 - 1.0)

static func position_of(w: float) -> float:
	var span := log(GREEN / MINIMUM) if w < GREEN else log(MAXIMUM / GREEN)
	return 0.5 + 0.5 * log(w / GREEN) / span

static func band(w: float) -> int:
	for i in range(1, EDGES.size()):
		if w < EDGES[i] or (i == 5 and w == EDGES[i]): return i
	return 8

const UNITS := {
	"":1.0, "m":1.0, "nm":1e-9, "um":1e-6, "µm":1e-6, "μm":1e-6,
	"mm":1e-3, "cm":1e-2, "km":1e3, "pm":1e-12, "fm":1e-15, "am":1e-18,
	"planck":MINIMUM, "ly":9.4607304725808e15, "pc":3.0856775814913673e16,
	"gpc":3.0856775814913673e25
}

static func parse_wave(value: String) -> float:
	var pattern := RegEx.new()
	pattern.compile("^(\\+?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?)\\s*([a-zA-Zµμ]*)$")
	var parts := pattern.search(value.strip_edges())
	if not parts: return NAN
	var suffix := parts.get_string(2).to_lower()
	if not UNITS.has(suffix): return NAN
	var number := parts.get_string(1).to_lower()
	if "e" in number and absf(number.get_slice("e",1).to_int()) > 308: return NAN
	var meters: float = number.to_float() * UNITS[suffix]
	return meters if is_finite(meters) and meters >= MINIMUM and meters <= MAXIMUM else NAN

static func format_wave(w: float) -> String:
	if w == MINIMUM: return "1.616e-35 m"
	if w == MAXIMUM: return "8.8e26 m"
	if w >= 1.0e-7 and w < 1.0e-6: return String.num(w * 1e9, 9) + " nm"
	if w >= 1.0e-6 and w < 0.001: return String.num(w * 1e6, 9) + " µm"
	if w >= 0.001 and w < 1000.0: return String.num(w, 12) + " m"
	var exponent := floori(log(w) / log(10.0))
	return "%se%d m" % [String.num(w / pow(10.0, exponent), 12), exponent]

func response(w: float, detector: int) -> Vector3:
	var i := band(w)
	if detector != 0 and detector != i: return Vector3.ZERO
	if detector == 5:
		var nm := clampf(w * 1.0e9 - 380.0, 0.0, 370.0)
		var c := xyz[int(nm)].lerp(xyz[mini(370, int(nm) + 1)], fmod(nm, 1.0))
		return Vector3(c.dot(Vector3(3.2406,-1.5372,-0.4986)), c.dot(Vector3(-0.9689,1.8758,0.0415)), c.dot(Vector3(0.0557,-0.2040,1.0570)))
	var t := log(w / EDGES[i-1]) / log(EDGES[i] / EDGES[i-1])
	if detector == 0:
		var u := log(w / MINIMUM) / log(MAXIMUM / MINIMUM)
		var color := Color.from_hsv(0.77 * (1.0 - u), 0.83, 1.0)
		return Vector3(color.r,color.g,color.b)
	var low := [Vector3.ZERO,Vector3(0.4,0.12,1),Vector3(1,0.03,0.4),Vector3(0.08,0.36,1),Vector3(0.35,0.02,0.8),Vector3.ZERO,Vector3(1,0.72,0.08),Vector3(0.08,1,0.73),Vector3(0.95,0.18,0.08)]
	var high := [Vector3.ZERO,Vector3(0.94,0.81,1),Vector3(1,0.41,0.07),Vector3(0.4,1,1),Vector3(0.15,0.11,1),Vector3.ZERO,Vector3(0.6,0.01,0.05),Vector3(0.09,0.28,1),Vector3(0.09,0.48,1)]
	return low[i].lerp(high[i], t)
