# Verification record

Tested with Windows x64, MSVC 14.52, Boost 1.87.0 and the standard Godot 4.7.2 stable build. The graphics test used the Compatibility renderer, OpenGL 3.3 and an NVIDIA GeForce RTX 5080.

| Test | Checked | Result |
| --- | --- | --- |
| build.cmd | Recompile the native library and run the standalone C++ assertions | Passed |
| tests/physics.cpp | Positive and negative extrema at 1.616e−35, 550e−9 and 8.8e26 m, inert storage, sweep through a cell, phase shift, retained momenta and downstream collapse | Passed |
| tests/physics.cpp | Resolve a quarter Planck wavelength at an 8.8e26 m coordinate, cancellation, off-centre convergence, oblique incidence, three parents and dispersion | Passed |
| tests/physics.cpp | Opposing packets advanced 1 m at once and in 100 slices, with identical stored event times | Passed |
| tests/integration.gd | Load native class, exchange snapshots, stimulate and reset | Passed |
| tests/sensor.gd | 4K target, centre and edge rays, band selection without state mutation, Shift-click, Clear and phase polarity | Passed |
| tests/sensor.gd | Read the central GPU pixel in each of nine positive-response cases and nine out-of-band controls | Passed |
| Clean staged copy | Import with no editor cache, run integration and GPU checks, start the main scene headlessly | Passed |

For the pixel test the brightest RGB channel must exceed 0.30 for a matching preset and stay below 0.15 for the control. This confirms gross response and rejection. It does not establish radiometric calibration. A preview captured from the presentation window is included in the repository. F12 saves the native sensor texture.

The timed loop uses ten warm-up frames and 30 measured frames, a 3840 × 2160 offscreen target, 1440 × 810 presentation and three calibration packets. It advances 0.001 m per measured frame and waits for frame_post_draw. The clean test averaged 7.17 ms per frame, including engine scheduling. Frame time depends on hardware, presentation settings, object count and overlap. No dense-scene performance claim follows from this run.

Important limits remain. Strict local Newton convergence does not certify every extremum or the earliest crossing. Accuracy starts with the binary64 inputs and the observer transform uses Godot's standard precision. The metric law, thin-screen feedback, regularized point response and diagnostic colors are explicit design choices. The physical wavelength is never clipped to make it visible. The shader samples and compresses the field for display. Only the Windows x64 binary was built and exercised.
