# GramoVox — Ivory Voice

GramoVox is a native JUCE audio effect for vintage vocal coloration. The approved Ivory Voice panel is in `References/Approved`. The plugin editor is built from independently drawn art and native interactive controls on a 768 × 480 logical canvas.

## Build on GitHub Actions

Extract the ZIP. Put the **contents** of the GramoVox folder at the root of your GitHub repository, including the hidden `.github` directory. Run **Build GramoVox** from the **Actions** tab. Both jobs build and run the portable DSP test before compiling a plugin.

| Job | Download from the completed workflow | Target |
|---|---|---|
| Windows x64 | `GramoVox-VST3-Windows-x64.zip` | `GramoVox.vst3` bundle |
| macOS | `GramoVox-AU-macOS-Universal.zip` | `GramoVox.component`, arm64 and x86_64 |

The Windows job verifies the x64 bundle layout. The macOS job checks both architectures and runs `auval -v aufx GmVx DaPr`. The GitHub workflow uses ad-hoc signing for AU validation. Developer ID signing and notarization are deployment steps. [GitHub-hosted runner reference](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)

To try a completed build, keep the Windows VST3 bundle intact in the host's VST3 plug-in path. For a macOS development build, install the AU bundle in `~/Library/Audio/Plug-Ins/Components` and rescan in the DAW. Select **LOST VOICE 1926** to hear and see the control settings in the approved reference.

## Local build

Windows needs Visual Studio 2022 Build Tools with the Desktop development with C++ workload and a Windows SDK. macOS needs Xcode with the command-line tools selected. The project requires CMake 3.24 or newer. It fetches the pinned JUCE 8.0.12 archive and verifies its SHA-256. For an existing JUCE checkout, set `GRAMOVOX_JUCE_DIR` to its absolute path. [JUCE CMake API](https://github.com/juce-framework/JUCE/blob/8.0.12/docs/CMake%20API.md)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target GramoVox_VST3
```

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target GramoVox_AU
```

Set `GRAMOVOX_PREVIEW_APP=ON` to build `GramoVoxPreview`. It can open the same native editor outside the DAW for visual checks. Pass an output directory to write 960 × 600 and 640 × 400 snapshots.

## Sound and controls

- **ERA** changes the intensity of the historical band limiting, phase response, stereo narrowing and transient softening. Zero is effectively dry after the control settles.
- **TONE** is centered at zero and moves from dark to forward within the historical response.
- **GRAIN** changes signal-dependent diaphragm roughness. **DRIVE** applies progressively stronger biased saturation and transient compression in dB.
- **HORN** brings in two broad resonances. **SURFACE** adds a gated shared shellac bed with rumble and irregular crackle.
- **DRIFT** modulates a shared fractional delay with slowly varying speed. **MIX** blends the wet signal with the latency-aligned dry path.

Mono and stereo insertion layouts are supported. The processor reports its 14 ms sample-rate-dependent latency to the host. The plug-in has 50 factory presets and user-preset save/load within the closed selector. The host can automate all eight musical parameters and Bypass. Knobs support drag, mouse wheel, keyboard arrows and double-click to reset. Plug-in state and the selected name persist in the DAW project.

## Project map

| Directory | Contents |
|---|---|
| `Sources/` | Portable DSP, spectrum capture, presets, JUCE processor and native editor |
| `Assets/` | Independent 3× and 5× artwork, fonts, vector icons and embedded assets |
| `References/` | Approved input, 3× and 5× reconstructed references and the minimum, maximum and bypassed states |
| `Specifications/` | Layout, design tokens, parameter map, telemetry, asset manifest and delivery table |
| `QA/` | Measured display data, test logs, small-size preview and visual comparison |
| `Tools/` | Artwork generator, specification generator, portable DSP verifier and native snapshot application |

For details on rebuilding the art and checking it in a host, see [Implementation notes](Specifications/implementation.md) and [Visual QA](QA/visual-qa-report.md).

JUCE is dual-licensed. Commercial closed-source distribution may require a commercial JUCE licence. This package contains OFL-licensed Fraunces and Source Sans 3, with their licence texts in `Assets/Fonts`. [JUCE licence terms](https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md)
