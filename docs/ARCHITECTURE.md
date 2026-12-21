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
│   ├── world.hpp                 prediction, threshold search and transfers
│   └── extension.cpp             RefCounted WaveWorld and snapshot ABI
├── scenes/Observatory.tscn       application entry
├── scripts/
│   ├── observatory.gd            sensor, camera, controller and upload
│   ├── spectrum.gd               optical response and emitter calibration
│   └── hud.gd                    controls, indicators and input shielding
├── shaders/sensor.gdshader       analytic ray intervals and spectral integration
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

A single simulation instance lives in a Godot RefCounted. Only the engine thread mutates it. Input supplies a wavelength in metres, a direction and a phase in cycles. The native constructor normalizes directions again at extended precision. Source IDs survive storage and re-emission. Each packet record stores its birth coordinate, birth distance, direction, initial support, eligibility time and a variable-length tone list.

The scheduler predicts the next event up to the latest current expiry. It retains that prediction across render calls. The simulator evaluates motion directly from birth records at the requested time. It processes all earlier events, rebuilding the prediction after each change. Injection invalidates the old prediction. Swept boxes contain the complete linear centre and radius trajectories. A median-split longest-axis BVH accelerates candidate pairs and a second BVH indexes zero-radius cell points. Both trees are ephemeral, with no fixed domain or spatial sampling interval.

For ties the scheduler uses contact, dispersion, arming, then overlap probe. A detected threshold strictly earlier than another event takes priority. Input settles contacts before checking threshold seeds. An event removes eligible supporting parents in one transaction. Stimulated emission replaces the incident packet and erases the cell before another search. The refractory distance only inhibits nucleation. Newly released packets can still encounter other cells.

Median BVH construction typically costs O(n log n). A query can visit every object. Dense overlap can generate O(n²) pairs, and each gradient evaluation currently scans all packets and tones. The next-event cache avoids repeated predictions on clean frames. Fast paths reject empty intersections and provably subthreshold envelope bounds. No physics population cap is applied. Dense cascades can stall the engine thread. A future worker must publish immutable snapshots and order commands by model time.

## Native interface

Use `ClassDB.instantiate("WaveWorld")` following extension import. The C ABI accepts finite Godot float arguments. All calls return a fresh PackedFloat64Array.

| Call | Operation |
| --- | --- |
| exchange() | Read only |
| exchange(distance) | Advance by nonnegative metres of light travel |
| exchange(-1.0) | Reset state and counters |
| exchange(w, dx, dy, dz, cycles) | Inject from the origin |

The six header fields are clock distance, active packet count, cell count, total collapses, releases and culls. Each following block of 14 doubles describes one active or frozen tone.

| Offset | Meaning |
| --- | --- |
| 0–3 | Centre xyz and support radius in metres |
| 4–7 | Unit propagation axis xyz and wavelength in metres |
| 8–11 | Attenuated amplitude, reduced phase in turns, sign (zero for mobile), owner ID |
| 12–13 | Signed cell peak or zero, then distance since packet birth at evaluation |

Snapshots are expendable. The simulation never reconstructs a wave from a snapshot. A cell retains full packets, original origins, directions, birth times, per-tone amplitude, phase, wavelength, momentum, lineage and freeze time. It can reconstruct a waveform at any offset.

## Rendering and input

The subviewport uses 3840 × 2160 pixels regardless of the presentation window. A Camera3D supplies transforms and projection queries. The canvas shader generates corresponding perspective rays and handles all 3D integration itself. A TextureRect presents the resulting image below the HUD. Sensor records are depth ordered and sent as four RGBA32F texels per tone. These are a list of objects. No simulation field is stored on a texture. The transport uses 32-bit position and log wavelength for rendering only. The current single texture is subject to the GPU maximum texture height.

A pixel shader analytically clips the ray to each ball and samples only that interval. Camera-centre ordering approximates depth for intersecting supports. Metric screens change subsequent ray directions before spectral selection. An invisible cell can therefore affect a visible packet behind it. Finite exposure, photon counting, a calibrated optical point spread function, general relativistic geodesics and global Maxwell propagation are outside this model.

The display preserves 16:9. Logical mouse positions are scaled to sensor coordinates, floored and offset by half a pixel. The direction from Camera3D.project_ray_normal is sent to the emitter. Its origin remains the world zero even when the camera moves. Steering is manual. HUD buttons shield their regions from injection.

## Dependency provenance

- [Godot 4.4 GDExtension interface](https://github.com/godotengine/godot/blob/4.4-stable/core/extension/gdextension_interface.h) is included with its notice. Only the stable C ABI is used.
- [Boost.Multiprecision](https://www.boost.org/library/latest/multiprecision/) is header-only here. The 1.87.0 source tar.bz2 used for this build had SHA256 af57be25cb4c4f4b413ed692fe378affb4352ea50fbe294a11ef548f4d527d89.
- [CIE 1931 2° standard observer](https://cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer), CIE 2019, DOI 10.25039/CIE.DS.xvudnb9b. The bundled 371 rows come from [Colour cmfs.py](https://github.com/colour-science/colour/blob/develop/colour/colorimetry/datasets/cmfs.py), mapping “CIE 1931 2 Degree Standard Observer”, extracted for 380 through 750 nm. The Colour license is included.
