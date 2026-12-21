# Wave-Substrate-Automata

A continuous-space wave and point-cell experiment for Godot 4. A native C++20 extension owns the field. A 3840 × 2160 optical pass reads snapshots and renders them through nine selectable detectors.

![Three visible calibration pulses in the field observatory](docs/observatory.png)

## Play on Windows x64

Extract the entire archive first. Double-click **Play.cmd**, or import **project.godot** into Godot 4.4+ and press **F5**. The included x64 DLL was tested in standard Godot 4.7.2. The launcher checks GODOT4, PATH, then D:\GameDev\Tools. You can also drop the engine executable on the launcher. For a fresh command-line checkout, run the engine once with `--headless --import` in the project directory before running it normally.

The initial view holds three calibration pulses. **Run field** advances that example. The first shot during calibration clears those pulses and runs a fresh field. The emitter and detector operate independently.

1. **Shift + click** at the centre to create two aligned 550 nm packets and a positive cell.
2. **Click** once to release it. Watch the release count and the downstream collapse. At the default rate, the 0.22 m separation takes about 0.63 wall seconds.
3. **C**, then **P** and **Shift + click** produce a negative cell. Switch the emitter to Planck and the detector to Full spectrum to see cross-band emission.
4. Select **Visible light** and disable contours with **V** to inspect the visible intensity alone. A hidden packet can still change the field.

| Input | Effect |
| --- | --- |
| Left click / Shift + click | Inject one / two waves from the world origin along the sensor ray |
| Right drag | Look in local yaw and pitch, with no automatic camera motion |
| W A S D / Q E / Z X | Translate, descend or rise, roll |
| Shift while moving / R | Move faster / restore the 3.048 m view |
| Space / C / K | Hold or run / clear / restore calibration |
| P / [ and ] | Change crest or trough / step by one nanometre |
| H / V / F12 | Hide HUD / toggle diagnostic contours / save the native sensor PNG to Godot user data |

Clear preserves the run state. Injection while paused still resolves instantaneous contacts. Wave motion is slowed for observation. A wall second advances light by 0.35 m, or about 1.17 ns of model time.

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

The build runs the native tests. The last test needs a graphics device and performs pixel readbacks. Look for PASS and check for assertion or shader errors. The current binary and launcher target Windows x64.

## Model and scope

Read the [equations](docs/MATH_MODEL.md), [architecture and data contract](docs/ARCHITECTURE.md) and [verification notes](docs/VALIDATION.md). This is a phenomenological scalar automaton. Signed curvature, threshold energy and emission are model rules. The solver refines local extrema and can miss events. The bolometric, metric and non-visible modes are diagnostic views. The visible mode uses tabulated standard-observer color matching. No detector selection enters the dynamics.

Third-party notices are in [third_party](third_party/). The Godot ABI header retains its MIT notice, Boost uses the Boost Software License, and the observer data was extracted from Colour under BSD-3-Clause.
