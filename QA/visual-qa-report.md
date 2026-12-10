# GramoVox Ivory Voice visual and build QA

## Reconstructed panel

- The authored canvas is 768 × 480. The 3× and 5× references are 2304 × 1440 and 3840 × 2400. The resizing range is 640 × 400 to 1600 × 1000 around a 960 × 600 default.
- The production artwork was assembled from a separate paper substrate, printed horn and color shapes, logos, glass, knob sockets, knob shadows, caps, markers and button plates. The file inventory contains the measured pixel dimensions and SHA-256 of every included artwork and typography file.
- Each of the eight controls has a distinct accessibility target, exact parameter ID and explicit pivot. The example values and positions were checked in the assembled image. Tone's neutral position and negative/positive extremes are represented. The preset is closed in every assembled reference.
- The 640 × 400 image was inspected alongside the approved image. The typographic balance, horn position, horizontal display, left trio, right stacked pairs, ERA layout, and red and gold bands carry through. The hand-shaped lettering, shading, grain and ink highlights differ slightly from the original render.
- The trace reference was produced with the same FFT and DSP code used by the editor. Its shape differs from the original concept because the playback signal and the measurement determine it. Minimum, active maximum and bypassed extreme renders are in `References/Extremes/`.
- The layer-based preview and the approved source are placed side by side in `reference-comparison.png`. The native JUCE snapshot tool in `Tools` can verify further differences on a target machine.

## Executed checks

| Check | Result |
|---|---|
| CMake DSP-only configure, Windows x64 build and CTest | Passed. See `ctest-results.txt`. |
| DSP behavior and numerical safety | Passed. Dry null and latency, aligned bypass, mono and stereo across test rates, historical bandwidth, bipolar tone, horn resonance, surface gating, preset ranges and the FFT queue. See `dsp-test-results.txt`. |
| JUCE processor, editor and native preview source compilation | Compiled to object files against JUCE 8.0.12 headers using a Linux cross-target. See `juce-source-check.txt`. |
| GitHub Actions workflow lint | Passed with actionlint 1.7.7. |
| Manifest, export dimensions and ZIP | Checked asset hashes, required references, preset and control counts, included workflow path, and ZIP CRC. |

## Pending target-host checks

The Windows VST3 and macOS AU wrappers require the configured CI jobs to link and package their binaries. This package was prepared locally and the workflow itself has yet to run on GitHub Actions. A signed production release and side-by-side native editor inspection in the target DAWs are pending. The previews in this archive are assembly renders from the production artwork. Final sound audition should use the intended microphones and vocal performances in a host.
