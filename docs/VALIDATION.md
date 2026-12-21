# Historical cascade verification

The results below describe the earlier metric-cascade build (dbfb70d). The persistent-cascade library was compiled only. The updated checks for escaped energy and shell retirement have not been run.

Built with Windows x64, MSVC 14.52 and Boost 1.87.0. The Godot 4.7.2 checks used the local Forward+ D3D12 configuration on an RTX 5080.

| Check | Result |
| --- | --- |
| Native signed collapse | Passed for Planck, green and horizon inputs. A single pulse and a subthreshold pair remain uncollapsed. Two spatially separated sources can also nucleate a cell. |
| Parent vectors | Two orthogonal parents retain their individual directions through release. A third packet triggers them. A fourth advances the resulting cell again. |
| Compression and recoil | The default two-parent recoil is isotropic at 550 nm. A stronger collapse increases both wavelength and amplitude in the same ratio. The originating cell rejects its own recoil. |
| Secondary contacts | Two cells a metre apart were formed at different times. The later recoil released the earlier cell. Its parents nucleated downstream. The long-run simulation accounted for all energy after the cascade ended. |
| Energy | Exact integer totals matched after collapse, stimulation, downstream formation and expiry, including escaped energy. The bridge reports a zero energy residual. |
| Mouse placement | Off-centre left and right clicks produce different positions. Translation, rotation, roll and the forward fallback plane were checked. |
| GPU | 4K readback showed black before arrival, visible recoil at the pulse peak with one stored cell and zero releases, and black after passage. Nine bands, opposite phase cancellation, input focus, clear and single-click live playback passed. |

The README image is the HUD during recoil arrival. The test reads the underlying 3840 × 2160 sensor independently of that presentation.

The 600-frame crossing workload from PERFORMANCE.md averaged 3.031 ms per frame with a 4.821 ms 99th percentile after this change. It keeps all 100 weak pulses on the sensor and avoids collapse. The ordinary spatial solver remains more expensive. A standalone 2 m advance of two 550 nm sources at ±0.1 m on x, both aimed down −z, took about 126 ms including the collapse. At 0.9 m separation the non-colliding case took about 0.2 ms. Heavy threshold searches can still interrupt 60 FPS playback.

These checks do not establish global extremum coverage or calibrated physical optics. The two-core exclusion, compression law, energy normalization and first downstream search direction are explicit modeling choices in MATH_MODEL.md.
