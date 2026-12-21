# Wave-Substrate-Automata

A continuous-space wave and point-cell experiment for Godot 4. A native C++20 extension owns the field. A 3840 × 2160 optical pass reads snapshots and renders them through nine selectable detectors.

![Arrival of the recoil from a two-pulse collapse](docs/observatory.png)

## Play on Windows x64

Extract the entire archive first. Double-click **Play.cmd**, or import **project.godot** into Godot 4.4+ and press **F5**. The included Windows x64 DLL is a compile-only build. Restart Godot after replacing it. The launcher checks GODOT4, PATH, then D:\GameDev\Tools. You can also drop the engine executable on the launcher. For a fresh command-line checkout, run the engine once with `--headless --import` in the project directory before running it normally.

The sensor starts black. **Click once** inside the sensor to launch a finite pulse from the clicked location on the camera-facing plane through world zero. The clock runs by default. For a centre click at the initial 3.048 m standoff and 0.70 m per wall second the leading edge arrives after **4.35 seconds**, the envelope peaks after **4.55 seconds**, and the trailing edge clears after **4.75 seconds**. Very low amplitudes round to black. A pulse can still be traveling away after the sensor has gone dark. The ARRIVAL readout is model time to the centre of a stationary, unobstructed detector.

The preview above was paused at the arrival of a metric recoil. Fine, moving interference fringes can change rapidly. Pause with Space and use F12 to save a HUD-free 4K exposure.

### Try a cell

1. Clear with **C**, pause with **Space**, and click twice at the same point near the centre at 550 nm.
2. Resume. Two pulses lock into a dark cell. A single spherical recoil travels to the sensor. Look for **RECOIL AT SENSOR** about 4.7 seconds after resuming. The release count stays zero.
3. Click the same location again. The third pulse stimulates the cell. The parents resume with their separate orientations. If their combined field reaches threshold beyond the old core, a new cell forms downstream and emits a new recoil. Use **Full spectrum** to observe secondary wavelengths.
4. Other cells can be stimulated by a passing recoil. A cell cannot stimulate itself with its own recoil.

### Set a wavelength

Click the numerical box. Bare numbers are metres. Examples include `1.616e-35`, `550 nm`, `5.5e-7`, `0.55 µm`, `1 planck`, `1e26` and `2 Gpc`. Supported suffixes are m, nm, um, µm, mm, cm, km, pm, fm, am, planck, ly, pc and Gpc. Press Enter or leave the box to apply. Escape restores the previous value. Invalid or out-of-range values leave the emitter unchanged and show a warning. The slider and preset menu update on commit.

| Input | Effect |
| --- | --- |
| Left click, including Shift-click | One finite pulse from the clicked world location, aimed along the pixel ray |
| Right drag | Rotate the detector plane |
| W A S D / Q E / Z X | Translate, descend or rise, roll |
| Shift while moving / R | Move faster / restore the 3.048 m view |
| Space / C | Hold or run / clear packets, cells, pending events and counters |
| P / [ and ] | Flip the launch phase / step by one nanometre |
| H / F12 | Hide HUD / save the native sensor PNG in Godot user data |

Clear preserves the run state. Input focus suspends keyboard shortcuts and camera motion. The selected band has no effect on the underlying simulation.

## Build and test

The prebuilt library requires no Boost installation. To rebuild, use an x64 Visual Studio developer prompt with MSVC, the Windows SDK and [Boost 1.87.0](https://archives.boost.io/release/1.87.0/source/boost_1_87_0.tar.bz2) extracted locally. Close any engine process holding the DLL.

```bat
set BOOST_ROOT=C:\deps\boost_1_87_0
build.cmd
set GODOT4=C:\path\to\Godot_v4.7.2-stable_win64.exe
"%GODOT4%" --headless --import
"%GODOT4%" --headless --script res://tests/integration.gd
"%GODOT4%" --script res://tests/sensor.gd
```

Use `build.cmd --library-only` to compile the DLL alone. Running `build.cmd` without arguments also runs the native tests. The last test needs a graphics device and performs pixel readbacks. Look for PASS and check for assertion or shader errors. The current binary and launcher target Windows x64.

## Performance

Playback remains at 0.7 metres of light travel per wall second. The solver groups waves by possible contact and refines two-source candidates at full precision. The renderer receives a compact snapshot. The [100-pulse benchmarks](docs/PERFORMANCE.md) describe earlier builds. This revision has no measured speedup.

At a fixed compression fraction, 1,000 collapses now remove the same fraction of stored energy as one previous collapse, up to rounding. Actual propagation requires external stimulation and qualifying interference. Once a shell clears the current detector and all cells, the scheduler retires it when it can rule out later interactions. Retired packets count toward escaped energy and cannot be brought back by moving the camera.

## Model and scope

Read the [equations](docs/MATH_MODEL.md), [architecture and data contract](docs/ARCHITECTURE.md) and [verification notes](docs/VALIDATION.md). This is a phenomenological scalar automaton. Signed curvature, threshold energy and emission are model rules. The solver refines local extrema and can miss events. Metric delay, Doppler response and non-visible colors are model approximations. The visible mode uses tabulated standard-observer color matching. No detector selection enters the dynamics.

Third-party notices are in [third_party](third_party/). The Godot ABI header retains its MIT notice, Boost uses the Boost Software License, and the observer data was extracted from Colour under BSD-3-Clause.
