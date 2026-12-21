# Historical performance at 100 pulses

These measurements predate the persistent-cascade changes. This build has no measured speedup or frame-rate guarantee. The stream and overlap workloads now place the detector at 60 m to keep all 100 pulses in flight under causal retirement. The application and the crossing workload retain the 3.048 m standoff.

Measured on Windows x64 using Godot 4.7.2, Forward+ with D3D12 and an RTX 5080. The application rendered a 3840 × 2160 sensor and a 1440 × 810 presentation window. VSync and the frame cap were off for these measurements. The checked-in project also supports the Compatibility renderer. Its timings can differ.

## Native simulation

The same C++ harness and MSVC /O2 flags were used on both revisions. The baseline was commit 805c87f. These timings cover simulation work only, excluding rendering and the Godot bridge. Each row describes an entire batch.

| Workload | Before | After |
| --- | ---: | ---: |
| 100 normal injections, each followed by 0.30 m advance | 334.21 ms | 2.78 ms |
| 100 simultaneous aligned injections | 22,780.70 ms | 0.42 ms |
| Predict the next event in that burst | Stopped after more than 120 seconds | 1.13 ms |
| 98 in flight, then two at the same instant, including collapse | — | 1.90 ms |
| 100 normal injections at ten per wall second, including advances | — | 15.68 ms |

The first row is about 120× faster. The simultaneous burst collapses into one cell with 100 stored parents. This is a required physical outcome. A scene that retains all 100 packets requires a pulse schedule or amplitude profile that avoids collapse.

## End-to-end frame measurements

The harness calls the normal frame controller, waits for frame_post_draw and measures throughput after 30 warm-up frames. This includes the CPU, rendering and engine scheduling, and excludes initial population and shader startup. It measures frame throughput rather than monitor latency or a GPU hardware timer.

| Workload | Frames | Mean | P95 | P99 |
| --- | ---: | ---: | ---: | ---: |
| 100 active, all 100 incident on the sensor | 600 | 2.954 ms | 3.291 ms | 3.785 ms |
| 100 active, overlapping full-strength pulses | 270 | 0.786 ms | 0.922 ms | 1.269 ms |
| 100 active, separated full-strength pulses | 600 | 0.758 ms | 0.905 ms | 1.188 ms |
| 100-row rendering replay, baseline | 180 | 4.625 ms | 6.079 ms | 7.427 ms |
| Same replay, optimized | 180 | 2.866 ms | 3.214 ms | 3.368 ms |

- **crossing** uses 100 wavelengths from 410 to 707 nm at amplitude 0.026, spaced by 0.0025 m. To keep all 100 within the finite sensor crossing for the measurement, the clock advances by a total of 0.006 m over warm-up and measurement. Each frame updates the full native world and renders all 100 rows. Population and propagation to the sensor took 20.97 ms before warm-up.
- **overlap** and **stream** use 100 default unit-amplitude 550 nm pulses, respectively spaced by 0.07 m and 0.30 m. They advance 0.7/60 m per frame. Only the shells at the sensor contribute light at any given time.
- **replay** supplies the same deterministic 100-row fixture without native physics, so both versions see identical inputs. The resulting frame throughput improved by about 1.6×. The two 4K images differed by at most one 8-bit channel level.

The 60 FPS budget is 16.67 ms. The measured steady workloads clear it. These runs do not bound all possible frames. Unrelated sources, many simultaneous metric paths, mixed carrier threshold searches, driver stalls and first-use compilation can cost more. The 100× improvement applies to the native workload above, not to total frame throughput.

## Why it is faster

- New packets have zero field at their leading edge. Injection invalidates the cached prediction and checks for a point contact at the launch location without rescanning old wave pairs.
- Common-origin packets share a retarded time. Nonoverlapping emission intervals stay disjoint. Independent overlapping groups are solved separately, with cell contacts and expiry still scheduled globally.
- A conservative test bounds the absolute envelope sum between launch, peak and trailing edges. Each interval is monotone for each envelope. The normalized compact Gaussian has absolute second derivative below 24, so linear interpolation error is bounded by three times the squared normalized interval length. Ambiguous intervals are subdivided or passed to the full solver. This uses event coordinates, without a spatial lattice.
- Identically timed coherent carriers can be summed at the source for event prediction. Each directional gain is at most one. Actual records and momenta remain separate. Temporal rejection uses guarded binary64 estimates, with phase reduction and qualifying leaf checks at native extended precision.
- The frame controller advances and samples in one call. It reuses image storage and skips repeated draws of a dark sensor. The shader computes the pixel geometry and metric delay once when all records share an origin. Each carrier retains its own envelope, phase, wavelength and amplitude.

## Reproduction

Use an x64 Visual Studio developer prompt and set BOOST_ROOT and GODOT4 as described in the README. Close any process using the DLL before rebuilding.

```bat
build.cmd
cl /nologo /std:c++20 /O2 /EHsc /MT /bigobj /I"%BOOST_ROOT%" /Isrc tests\throughput.cpp /Fobuild\throughput.obj /Febuild\throughput.exe
build\throughput.exe
"%GODOT4%" --headless --import
"%GODOT4%" --rendering-method forward_plus --rendering-driver d3d12 --disable-vsync --script res://tests/performance.gd -- crossing 600
"%GODOT4%" --rendering-method forward_plus --rendering-driver d3d12 --disable-vsync --script res://tests/performance.gd -- overlap 270
"%GODOT4%" --rendering-method forward_plus --rendering-driver d3d12 --disable-vsync --script res://tests/performance.gd -- stream 600
"%GODOT4%" --rendering-method forward_plus --rendering-driver d3d12 --disable-vsync --script res://tests/performance.gd -- replay 180
```

Append an absolute PNG path after the frame count to capture the final sensor texture. For comparison with the baseline, use the same replay script and scene configuration. The six-argument injection overload is required only by the crossing workload.
