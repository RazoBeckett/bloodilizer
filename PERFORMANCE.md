# Native rendering and performance

Bloodshot was cloned with `--depth 1` into `/tmp/bloodshot` at `a08a238`. Files inspected include `ARCHITECTURE.md`, `src/scene/scene3d.blood`, `src/scene/scene3d_abi.blood`, and Linux GPU `packet.c`, `dispatch.c`, and `reuse.wgsl.inc`.

Bloodshot constructs scene data in Blood and renders through a native host. Its Linux renderer uses wgpu/WGSL with cached pipelines, resident mesh data, and packed draw packets. Its macOS path uses Metal. Neither is a pure-Blood software renderer. Blodilizer retains the corresponding architecture—Blood simulation and native GPU rendering—but uses OpenGL rasterization rather than importing the offline path tracer. No Bloodshot code was copied.

The live path uses resident indexed meshes, instanced batches, projected-size mesh detail, one low-detail glow pass, batched fibrin, and reused spatial-hash storage. Four-sample MSAA is disabled. Fine procedural noise was replaced with cheaper material variation. Presentation is uncapped (`swap interval 0`); FPS measures completed application frame intervals, not display scanouts.

An offscreen scene target adapts between 40% and 100% of drawable resolution to pursue an 8.5 ms frame budget. It starts at 80%, increases when comfortably within budget, and decreases when overloaded. The FPS overlay remains at native resolution. This trades sharpness for responsiveness under GPU load; it cannot prevent OS scheduling stalls or guarantee a minimum rate on all hardware.

To measure: `BLODILIZER_FRAMES=3000 BLODILIZER_FULLSCREEN=1 sh run.sh`. The process prints average FPS, p99 frame duration, worst frame duration, and final resolution scale after 120 warm-up frames. The 4096-frame timing buffer is bounded. Use `BLODILIZER_MODE=3` for clotting. Play local music to exercise audio-driven bursts.

Measured on this Intel UHD (TGL GT1) desktop: 900-frame windowed run, 267.5 FPS average, p99 4.87 ms, worst 7.54 ms; 3000-frame fullscreen run with local music, 215.4 FPS average, p99 6.81 ms, worst 12.75 ms. Both reached 100% rendering scale. These are application throughput measurements, not a promise of a minimum rate or display refresh rate.

Fullscreen clotting run: 164.0 FPS average, p99 7.46 ms, worst 9.55 ms, final scale 82%. Four simulation tests and `blood check` passed. Lint reports advisory messages for a 96-byte copyable cell and indexed scratch-grid clearing.
