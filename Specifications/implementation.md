# Ivory Voice implementation

## Artwork reconstruction

The input reference defines the composition, hierarchy and palette. The new panel builds on a procedural warm ivory substrate. The flare and bell are original Bézier geometry with a lithographic pigment layer. The ERA sunburst, bottom rules and edge treatments are designed on the same logical grid. The product title is composed from Fraunces Italic, shaped to fit the panel and given a separate custom underline. The D.A PRODUCTION mark uses Source Sans 3 Black Italic.

The seven secondary controls use two shared sizes. Each instance has its own bounds, pivot, parameter ID, displayed value and focus target. Each family supplies separately rendered cap, socket, fixed drop shadow and pointer sprites. The pointer rotates about the documented center. The directional lighting and cast shadows stay fixed. Printed ticks, the bipolar neutral mark, section frames, numerical values, preset chevrons, and focus states use JUCE drawing primitives. The complete reference is kept in `References` for comparison. Runtime art is embedded in the binary, so the DAW plug-in has no asset-folder dependency.

### Regenerate the references

Install NumPy and Pillow in a Python environment, then build `gramovox-dsp-check`. The program runs the DSP checks and can export the measured traces used for the assembled reference and the active maximum.

```text
gramovox-dsp-check QA/preview-spectra.json QA/maximum-spectra.json
python Tools/build-art.py
python Tools/build-specs.py
```

The 5× assets are rendered directly at their authored quality. The 3× files use Lanczos downsampling. After editing a control position, regenerate the JSON and the matching C++ geometry from the same layout table in `Tools/build-art.py`. The supplied raster reference uses a synthetic two-formant input processed by the DSP. A DAW session shows its own audio measurement and will differ.

## Audio integration

The eight IDs and the utility Bypass ID are stable in APVTS. Audio parameter values are read through atomic snapshots at block entry, with continuous sample smoothing inside the engine. A compensated delay is the center of the wet-path pitch excursion. The Mix-zero and bypassed dry path uses the same fixed delay. Surface generation is gated by signal envelope, ERA, Mix, Surface and Bypass. The processing loop uses preallocated buffers and does no UI work.

The audio callback writes stereo-folded input and output sample pairs to a bounded SPSC queue only while the editor is open. The editor measures a Hann-windowed FFT, smooths and scales the bins, and draws both curves at a 30 Hz maximum. Playback stop and bypass let the traces decay. Control values and interaction feedback are driven by parameter or component state. The preset files are local and the DAW state is a versioned ValueTree XML payload.

## Next validation in a DAW

Run the included GitHub workflow and download its platform artifacts. Load **LOST VOICE 1926**, compare the panel against the supplied approved image at 960 × 600 and minimum size, then check preset save/restore, Bypass, host automation, and mono/stereo vocal playback in the target DAWs. Use the screenshot helper when a pixel comparison of the native editor is needed.
