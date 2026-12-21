# Architecture

## Source tree

```text
Wave-Substrate-Automata/
├── project.godot                 1440 × 810 logical UI, aspect preserved
├── Play.cmd                      Windows engine discovery and import
├── build.cmd                     MSVC build and native tests
├── wave.gdextension              ABI entry and platform mapping
├── bin/wave.dll                  Windows x64, static C++ runtime
├── src/
│   ├── field.hpp                 precision, field jets, packet, point, BVH
│   ├── recoil.hpp                compression, energy split and downstream search
│   ├── pair_search.hpp           local two-source candidate prediction
│   ├── world.hpp                 prediction, threshold search and transfers
│   └── extension.cpp             RefCounted WaveWorld and snapshot ABI
├── scenes/Observatory.tscn       application entry
├── scripts/
│   ├── observatory.gd            sensor, camera, controller and upload
│   ├── spectrum.gd               optical response and emitter calibration
│   └── hud.gd                    controls, indicators and input shielding
├── shaders/
│   ├── sensor.gdshader          direct detector sampling and metric delay
│   └── present.gdshader          presentation-only downsampling
├── data/cie1931.txt              380–750 nm standard observer samples
├── tests/
│   ├── physics.cpp               standalone invariant tests
│   ├── integration.gd            headless native bridge test
│   └── sensor.gd                 GPU, input and observer independence
├── third_party/                  Godot 4.4 header and dependency notices
└── docs/                         model, architecture, validation and preview
```

Godot resource UID sidecars travel with the scripts. Local imports and compiler products under .godot/ and build/ are ignored. The build creates build/.gdignore so the editor will skip MSVC object files.

## Ownership and event flow

One RefCounted owns a native World. The engine thread is its only writer. The clock is light travel in metres. The observer reads immutable packed snapshots. It cannot set the world spectrum. A packet is one immutable launch record, with a unit axis, position, birth distance, half-width and variable list of tones. Each tone retains its source ID, wavelength, amplitude, launch phase and momentum.

The scheduler predicts a leading-edge hit, dispersion expiry, overlap probe or collapse and keeps that prediction across display frames. New input and topology changes invalidate it. A longest-axis median BVH indexes swept bounding spheres and a separate BVH indexes point cells. The actual region is a moving annulus in 3D. Outer boxes are conservative. The exact leading-edge time is computed from source-to-cell distance.

At collapse the World stores each original packet with its own freeze time, volume, compression work and retained energy. src/recoil.hpp defines the volume integral, radiated share and forward extremum search. Metric shells use a separate live list. They share the cell BVH and event clock with ordinary packets. Their emitter IDs exclude immediate feedback, and they never consume themselves when they stimulate another cell. Release restores independent packets. A pending downstream event carries a group ID, a candidate position and a time. It must pass a fresh support and signed-field check to create a cell.

Coincident carriers have a bounded temporal search. For two separate single-tone launches in a well-scaled range, a binary64 solver works in local coordinates and brackets the candidate with up to 28 subdivisions. The native 155-digit solver refines the final candidate and checks support, curvature and threshold. Ineligible or unsuccessful searches fall back to the general solver. Both methods search local extrema and may choose different peaks.

The scheduler groups packets by overlapping retarded times at a common launch point. For scattered sources it uses launch separation, support thickness and remaining lifetime to group possible interactions. Cell contacts and expiries remain global. BVH construction typically costs O(n log n). Dense clusters can still require O(n²) candidate pairs and repeated field evaluation.

After advance, the scheduler removes shells that have passed the current detector and all cells when future interactions can be ruled out. The one-argument advance assumes the initial detector position. A cached clearance time avoids scanning every wave each frame. Source changes, interactions and observer displacement can force an earlier update. Removal invalidates indexed predictions and transfers the wave budget to escaped energy.

## Native interface

Use `ClassDB.instantiate("WaveWorld")` following extension import. The C ABI accepts finite Godot float arguments. All calls return a fresh PackedFloat64Array.

| Call | Operation |
| --- | --- |
| exchange() | Read with reference point zero |
| exchange(x, y, z) | Read with phase and radial offset referenced to the detector centre |
| exchange(distance) | Advance by nonnegative metres of light travel |
| exchange(distance, x, y, z) | Advance and return one full observer snapshot |
| observe(distance, x, y, z) | Advance and return a compact playback snapshot |
| exchange(-1.0) | Reset state, energy accounts, pending events and counters |
| exchange(-2.0) | Return injected, mobile, trapped, recoil, escaped and residual energy |
| exchange(w, dx, dy, dz, cycles, x, y, z) | Inject at the specified world point with unit amplitude |
| exchange(w, dx, dy, dz, cycles) | Inject from the origin with unit amplitude |
| exchange(w, dx, dy, dz, cycles, amplitude) | Inject with a specified positive amplitude |

Both methods bulk-copy a contiguous array into Godot. The six header fields are clock distance, active packet count including recoil, cell count, total collapses, releases and culls. Each following block of 14 doubles describes one active or frozen tone for `exchange`. For `observe`, the header still counts the entire world, while the rows include possible sensor intersections, the closest later arrival for the HUD and one metric record per cell. Unused tone fields in metric records are zero.

| Offset | Meaning |
| --- | --- |
| 0–3 | Launch point and half-width, or cell point and core radius, in metres |
| 4–7 | Unit propagation axis xyz and wavelength in metres |
| 8–11 | Launch amplitude, reduced reference phase in turns, sign (zero for mobile), owner ID |
| 12–13 | Signed peak for a cell, 1 for a metric wave, 0 for ordinary light, followed by reference lag |

Snapshots are expendable. The simulation never reconstructs a wave from a snapshot. A cell retains full packets, original origins, directions, birth times, per-tone amplitude, phase, wavelength, momentum, lineage and freeze time. It can reconstruct a waveform at any offset.

## Rendering and input

The 3840 × 2160 SubViewport computes one measurement per pixel, independent of the presentation size. Camera3D is a pose for the detector plane. The hardware pixel pitch is 9.375 µm. The CPU click map and the GPU use the same pixel centres, local basis and inverted screen y axis. The click ray passes through a virtual projection plane 32 mm in front of the detector. It intersects the camera-facing plane through the origin. If that plane lies behind the eye or contains the eye, use a 50 mm forward plane. Both position and direction reach the native emitter.

Four RGBA32F texels describe each rendering record. A unique record per cell comes first for metric integration. Active, in-band tones follow in wavelength order. A sensor-only broad phase rejects a shell farther from the centre than its half-width plus the detector half-diagonal and a conservative per-cell delay budget. This does not cull the native wave. There is a hardware limit on the height of the record texture.

The shader evaluates local retarded distance at the detector pixel. Only the optional metric integral samples a path through 3D space. A separate presentation shader filters the 4K output for the smaller window. The HUD and preview filter are absent from F12 captures. A true zero signal is black. No diagnostic rings, particle sprites or cell glow are drawn.

The LineEdit owns keyboard interaction while focused. Its text survives frame-by-frame HUD updates. Enter commits and Escape cancels in the input handler before shortcuts. Focus loss commits once. The controller suppresses polled movement as well as discrete keys. Preset selection, slider motion and text commits synchronize through the same wavelength property. Numeric validation uses an anchored decimal grammar and binary64 metres. A presentation string is never parsed back into the simulation unless edited.

## Dependency provenance

- [Godot 4.4 GDExtension interface](https://github.com/godotengine/godot/blob/4.4-stable/core/extension/gdextension_interface.h) is included with its notice. Only the stable C ABI is used.
- [Boost.Multiprecision](https://www.boost.org/library/latest/multiprecision/) is header-only here. The 1.87.0 source tar.bz2 used for this build had SHA256 af57be25cb4c4f4b413ed692fe378affb4352ea50fbe294a11ef548f4d527d89.
- [CIE 1931 2° standard observer](https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer), CIE 2019, DOI 10.25039/CIE.DS.xvudnb9b. The bundled 371 rows come from [Colour cmfs.py](https://github.com/colour-science/colour/blob/develop/colour/colorimetry/datasets/cmfs.py), mapping “CIE 1931 2 Degree Standard Observer”, extracted for 380 through 750 nm. The Colour license is included.
