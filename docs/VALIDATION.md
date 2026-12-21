# Verification record

Windows x64, MSVC 14.52, Boost 1.87.0, standard Godot 4.7.2, Compatibility renderer on an NVIDIA RTX 5080.

| Test | Assertions exercised |
| --- | --- |
| build.cmd / tests/physics.cpp | Causal shell before, at and after transit at Planck, green and horizon wavelengths. Stable signed cells, one swept contact, 200 further advances without recurrence, expiration, momentum, common-source cancellation, delayed cell in a wake and identical sliced event timing. |
| tests/integration.gd | Scientific notation and all requested units, invalid and out-of-range text, native observer reference, cell release, full reset. |
| tests/sensor.gd | Mouse routing, Shift-click emits once, entry focus, Enter and Escape, editing through refresh, preset and slider synchronization, physical corner position, 4K pre-arrival darkness, peak fringes, tilt response, post-passage darkness, all nine band checks, opposite-phase cancellation, passive dark cell, empty state after clear. |

The GPU test advances the native model directly at selected times, waits for frame_post_draw and reads the 3840 × 2160 texture. The README preview is the presentation window at 3.188 m of light travel, including HUD. At the default 0.70 m/s playback rate this is about 4.55 wall seconds after injection.

## Audit findings

The old shader integrated every visible packet along a perspective ray and added analytic display contours. Startup injected three example waves. A modified click could emit a pair. A multi-tone release could qualify for collapse without another packet, and contact treated a point anywhere inside a support as an incoming front. The current model removes the demonstration injections and contour code, evaluates a finite retarded field at each detector coordinate, tests leading edges, and separates packet identity from tone count.

The tests do not establish exact global peak coverage, arbitrary-precision GPU evaluation, dense-scene frame rates or calibrated physical optics. See MATH_MODEL.md for the numerical choices.
