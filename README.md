# bloodilizer

**A native Blood 0.0.23 music visualizer that turns system playback into a living bloodstream.**

Blodilizer listens to the current system output and drives a 3D biological art experience. Red cells move through a vessel, deform under changing flow, and burst into fragments on selected musical hits. Bass and sub-bass propel cells toward the camera. Beat transients create sharp flow surges, tempo shapes the pulse, and separate frequency bands affect pressure, oxygen exchange, vessel light, and particle trails.

The scene starts empty. Cells and motes appear while playback exceeds the silence gate and fade away when the sound falls below it. The simulation and its audio responses run in Blood. A native C host provides SDL2, OpenGL, font drawing, and PulseAudio-compatible output capture. Audio comes from the output monitor, so no microphone is needed.

## Run

On Linux, install Blood 0.0.23 and the development packages for SDL2, SDL2_ttf, GLEW, OpenGL, and PulseAudio. PipeWire with PulseAudio compatibility works. X11 or XWayland is required by the current OpenGL host.

```sh
sh run.sh
```

The launcher builds `build/blodilizer` when it is missing or when the Blood source, native host, package manifest, or rhythm analyzer has changed. To build directly, run `blood build -o build/blodilizer`.

## Controls

- **F3** opens or closes settings. Drag sliders for audio sensitivity, silence gate, cell density, cell size, burst frequency, particle trails, bloom, exposure, vignette, and cell lifetime. These visual settings reset when the app restarts.
- **F2** toggles the FPS display.
- **1–5** selects circulation, capillary transit, oxygen exchange, clotting, and immune surveillance.
- **WASD** moves the camera. **Q/E** move vertically. Right-drag looks around and the scroll wheel changes the lens.
- **F** toggles fullscreen. **R** resets the camera. **Space** pauses the simulation. **+ / -** adjusts audio sensitivity. **F9** saves a BMP screenshot. **Esc** exits.

## Audio mapping

The native audio analyzer uses a windowed FFT, six frequency bands, log-domain spectral flux for transients, and a rolling autocorrelation estimate for tempo. Sub-bass and bass increase forward flow. Attacks produce short surges and traveling disturbances. Low-mid energy drives vessel swirl and platelet activity. Midrange changes oxygen exchange. Upper mids and treble brighten membrane and vessel lighting and animate particles. Beat rate changes the pulse pace. The F3 silence gate controls when new cells arrive and when the stream clears.

At ordinary playback levels, about 70% of red-cell slots can burst. Loud peaks can make every red cell eligible. Bursts are permanent for that cell. Audio brings replacement cells into the stream.

## Biological art direction

Red cells use procedural biconcave meshes with shear and constriction deformation, collisions, and low-flow aggregation. The renderer adds wrapped diffuse light, red transmission, cool fill, floating-point bloom, and depth-tested motes. Platelet activity forms an illustrative fibrin network, while leukocytes follow foreign bodies.

The simulation exaggerates dimensions, cell density, molecular scale, timescales, and audio coupling for visual impact. Its flow, oxygen, immune, and coagulation behavior is not a quantitative biological model or medical software.

## Research and implementation notes

- Red-cell deformability: [Huisjes et al. 2018](https://www.frontiersin.org/journals/physiology/articles/10.3389/fphys.2018.00656/full) and [the 2025 review](https://www.mdpi.com/2079-6374/15/9/566).
- Microvascular constriction: [Man et al. 2020](https://pubs.rsc.org/en/content/getauthorversionpdf/d0lc00112k).
- Real-time wrap lighting and subsurface scattering approximations: [NVIDIA GPU Gems, chapter 16](https://developer.nvidia.com/gpugems/gpugems/part-iii-materials/chapter-16-real-time-approximations-subsurface-scattering).
- Bloom implementation reference: [LearnOpenGL physically based bloom](https://github.com/JoeyDeVries/LearnOpenGL/tree/master/src/8.guest/2022/6.physically_based_bloom).
- Tempo tracking combines onset strength and rolling autocorrelation, informed by [librosa beat tracking](https://librosa.org/doc/latest/generated/librosa.beat.beat_track.html). The frequency and onset analysis also draws on ideas studied in [Neurafly](https://github.com/emiliano-go/neurafly), cloned for reference during development.

More details are in [LIGHTING.md](LIGHTING.md) and [PERFORMANCE.md](PERFORMANCE.md).
