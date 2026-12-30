<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/bloodilizer-dark.svg">
    <img alt="Bloodilizer" src="assets/bloodilizer-light.svg" width="520">
  </picture>

**A native, audio-reactive journey through the living bloodstream.**

[Run it](#run) · [Controls](#controls) · [Audio response](#audio-response) · [Science and art](#science-and-art)
</div>

Bloodilizer is a desktop audiovisual experience written in [Blood 0.0.28](https://github.com/anomalyco/blood/tree/v0.0.28). It listens to system playback and turns the music into a microscopic world of deforming red cells, oxygen exchange, immune activity, and glowing vascular flow.

- **A native 3D scene.** Blood simulation with a C host for SDL2, OpenGL, fonts, and system audio capture.
- **Music shapes the environment.** Bass, transients, tempo, and frequency bands affect forward flow, pressure, lighting, and motion.
- **A living stream.** Cells enter and fade with audible activity; selected red cells burst on musical hits, leaving room for new ones to arrive.
- **Designed to explore.** Move through circulation, capillary transit, oxygen exchange, clotting, and immune surveillance.

## Run

Linux with Blood 0.0.28, SDL2, SDL2_ttf, GLEW, OpenGL, and PulseAudio development packages is required. PipeWire with PulseAudio compatibility is supported. The current OpenGL host uses X11 or XWayland.

```sh
sh run.sh
```

The launcher builds `build/blodilizer` when needed. To build directly:

```sh
blood build -o build/blodilizer
./build/blodilizer
```

## Controls

- **F3** opens settings. Adjust audio sensitivity, silence gate, cell density and size, burst frequency, particle trails, bloom, exposure, vignette, and cell lifetime.
- **F2** toggles the FPS display.
- **1–5** switches between circulation, capillary transit, oxygen exchange, clotting, and immune surveillance.
- **WASD**, **Q/E** move. Right-drag looks around; the scroll wheel changes the lens.
- **F** toggles fullscreen, **R** resets the camera, **Space** pauses, **+ / -** adjusts audio sensitivity, **F9** saves a BMP screenshot, and **Esc** exits.

## Audio response

System output is captured through its monitor source; no microphone is needed. A windowed FFT separates the signal into frequency bands, spectral flux detects attacks, and rolling autocorrelation estimates tempo.

Sub-bass and bass accelerate cells toward the camera. Percussive attacks add sharp flow surges and traveling disturbances. Low-mid energy swirls plasma and stirs platelet activity; midrange shifts oxygen exchange; upper mids and treble animate membrane light and particle trails. Tempo changes the pulse pace. During silence, the environment clears instead of freezing in a populated state.

## Science and art

Red cells use procedural biconcave meshes and illustrative deformation under shear and constriction. The scene connects circulation with oxygen conditions, platelet activity, fibrin growth, and leukocyte pursuit. Lighting uses wrapped diffuse response, red transmission, cool fill, floating-point bloom, and depth-tested motes.

This is an audiovisual artwork, not a quantitative biological model or medical software. It exaggerates cell scale, density, timescale, and the coupling between sound and biology.

### References

- Red-cell deformability: [Huisjes et al. 2018](https://www.frontiersin.org/journals/physiology/articles/10.3389/fphys.2018.00656/full) and [2025 review](https://www.mdpi.com/2079-6374/15/9/566).
- Microvascular constriction: [Man et al. 2020](https://pubs.rsc.org/en/content/getauthorversionpdf/d0lc00112k).
- Real-time subsurface scattering approximation: [GPU Gems, chapter 16](https://developer.nvidia.com/gpugems/gpugems/part-iii-materials/chapter-16-real-time-approximations-subsurface-scattering).
- Bloom: [LearnOpenGL physically based bloom](https://github.com/JoeyDeVries/LearnOpenGL/tree/master/src/8.guest/2022/6.physically_based_bloom).
- Tempo analysis: [librosa beat tracking](https://librosa.org/doc/latest/generated/librosa.beat.beat_track.html). Audio-analysis ideas were also informed by [Neurafly](https://github.com/emiliano-go/neurafly).

Implementation notes: [lighting](LIGHTING.md) · [performance](PERFORMANCE.md).
