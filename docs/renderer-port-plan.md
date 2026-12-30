# PS4 GTA V Renderer Port Plan

## Current baseline

The project currently builds Dear ImGui core and the OpenOrbis DualShock 4 input backend. It does not yet submit ImGui draw data to GTA V's graphics pipeline.

## Renderer research

- `Faultz/liborbisrender` is a relevant PS4 ImGui/GNM overlay reference. It contains a GNM ImGui draw backend and render hooks, but its implementation uses Sony SDK C++ GNMX types (`gnm.h`, `gnmx.h`, `shader_liveediting.h`), PSSL shader compilation, and several submodules.
- The current OpenOrbis toolchain exposes the lower-level GNM driver headers, but its public include tree does not provide the GNMX C++ wrapper headers used by that renderer. Directly copying the upstream implementation into this OpenOrbis build would therefore be incorrect.
- The OpenGNM project provides an OpenOrbis-compatible lower-level GNM API and is a better foundation for a port. It is not itself a GTA V overlay renderer; the game-frame integration and safe draw-data submission still need to be implemented.

## Required implementation stages

1. **Build-surface validation**
   - Pin the OpenGNM dependency and shader compiler revisions.
   - Confirm the OpenOrbis cross-build and required GNM/video-out symbols link in CI.
   - Keep the existing PRX bootstrap and controller backend intact.

2. **Frame-path observation**
   - Add a non-invasive frame/flip observation path.
   - The first in-game test must only count callback invocations and pass the game's original submission through unchanged.
   - Do not allocate GPU resources or modify the game's command buffers in this stage.

3. **Renderer resource initialization**
   - Validate display-buffer metadata and supported pixel formats.
   - Add bounded GPU-visible allocations and explicit cleanup.
   - Compile and package the minimal overlay shaders.

4. **Minimal draw submission**
   - Add the smallest possible overlay draw (a test rectangle).
   - Preserve the game's original command submission and synchronization.
   - Add diagnostic counters and failure handling before enabling ImGui draw data.

5. **Dear ImGui backend**
   - Upload ImGui vertices/indices and font texture using the selected GNM path.
   - Implement clipping/scissor and per-command texture binding.
   - Connect the existing controller backend once rendering is stable.

6. **Validation**
   - CI must compile/link the PRX and verify expected symbols/artifacts.
   - Real PS4 testing in GTA V is required to confirm the overlay appears and remains stable.
   - A CI pass alone is not proof of an in-game renderer.

## Safety constraints for this project

- Never assume a flip hook is called by every title or every graphics path.
- Never change the game's submission count, command-buffer pointers, or synchronization until the observation stage is verified.
- Avoid unbounded allocations, blocking waits in the render callback, and initialization from an unsafe constructor context.
- Keep each test isolated so a failed stage can be reverted without disturbing the working PRX bootstrap.
