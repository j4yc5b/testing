# Dear ImGui GTA V PS4 Menu

A C++ PlayStation 4 PRX project using the OpenOrbis PS4 Toolchain and Dear ImGui. The goal of this project is to build an in-game **GTA V menu for PS4** with Dear ImGui as its user interface.

## Project goal

This repository is intended to become a GTA V menu that can be loaded as a PS4 PRX. Dear ImGui provides the menu interface: windows, tabs, buttons, toggles, sliders, lists, and other controls. GTA V-specific functionality and game integration are separate pieces and must be added deliberately.

## Controller input backend

The project includes an initial OpenOrbis DualShock 4 backend:

- Opens a standard controller with `scePadOpen()` and reads it with `scePadReadState()`.
- Maps the D-pad and left analog stick to Dear ImGui gamepad navigation.
- Maps Cross, Circle, Square, Triangle, L1/R1, L2/R2, L3/R3, and Options to Dear ImGui gamepad keys.
- Sends neutral gamepad states after failed reads or disconnection so stale button presses are not retained.
- Returns a fresh input sample and exposes controller initialization, open, connection, last-error, and read-failure status.

### Menu controls

- **D-pad Down + Cross:** Opens the menu only when it is closed.
- **D-pad Down + Cross while open:** Does not reopen or reset the menu; the buttons remain available for normal navigation.
- **Circle held continuously for 500 ms:** Closes the menu.
- **Circle released early, invalid input, disconnection, or monotonic-clock failure:** Cancels the close gesture.

The Circle hold uses `CLOCK_MONOTONIC`, so its duration does not depend on the game's frame rate. The opening chord remains latched until a valid controller sample confirms that at least one chord button has been released.

The GoldHEN submit-and-flip hook calls `PRX_MenuFrame(displayBufferIndex)` once per intercepted game frame. It polls the controller, advances ImGui, builds the placeholder window, and calls `ImGui::Render()`. The hook passes the game's display-buffer index through for future renderer integration; it does not modify the game's command buffers.

## Lifecycle and rendering limitations

The initial lifecycle uses user ID `1` and controller index `0`. If the active PS4 account has a different user ID, the caller must pass the correct ID to `ImGui_ImplOrbisPad::Init(user_id, controller_index)`.

The PRX exposes the GoldHEN plugin-manager callbacks `plugin_load` and `plugin_unload`. `plugin_load` initializes Dear ImGui/controller input and installs a GoldHEN SDK detour on `sceGnmSubmitAndFlipCommandBuffers`; `plugin_unload` removes the detour and destroys the ImGui context. The module-level `module_start`/`module_stop` handlers remain separate.

A PS4-compatible renderer is still required. The build compiles OpenGNM for OpenOrbis and links its GNM driver dependencies. A GoldHEN SDK detour now provides a real submit-and-flip frame callback. This is not yet a renderer: no overlay command buffer, compatible shader binaries, game render-target binding, or GPU submission is implemented. The callback currently creates ImGui draw data only. Dear ImGui's standard desktop renderers cannot simply be assumed to work on PS4.

The CPU-side font atlas is built during initialization. A renderer must still upload the atlas and assign a valid texture ID before the font can be displayed.

**Current limitation:** This is still a rendering-integration prototype, not a finished in-game menu. Dear ImGui does not automatically draw to the PS4 screen. OpenGNM and the GoldHEN frame hook are built, but the actual ImGui GPU renderer and GTA V render-target integration are not implemented yet. A successful build does not prove that the menu is visible in-game. A successful PRX build proves that the module, ImGui core, and controller backend compile and link; it does not prove that the menu is visible in-game or that controller input is being polled every frame.

## Build with GitHub Actions

Push to `main`, `imgui-prx-bootstrap`, or `placeholder-menu-down-x`, or run **Build PS4 ImGui PRX** manually from the Actions tab. The workflow downloads the pinned OpenOrbis v0.5.4 LLVM 18 toolchain, builds OpenGNM at commit `4b295ca54c82c83acf308d1c646a2dfa9ae57350`, fetches GoldHEN Plugin SDK at commit `bcea3c7ef01dac6d7f9f49ebf9e90fe66d86f5f7`, downloads Dear ImGui v1.91.9b, builds the PRX, checks plugin/frame-hook exports, and uploads the artifact.

## Local build

Install the OpenOrbis PS4 Toolchain, Clang/LLVM, and Git. The workflow automatically fetches OpenGNM; for a local build, fetch it at the pinned commit and build its library before building the PRX:

```sh
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
mkdir -p third_party
git clone --depth 1 --branch v1.91.9b https://github.com/ocornut/imgui third_party/imgui
git clone https://github.com/PS4-OpenGNM/opengnm third_party/opengnm
git -C third_party/opengnm checkout 4b295ca54c82c83acf308d1c646a2dfa9ae57350
cp third_party/opengnm/config.orbis.mak third_party/opengnm/config.mak
make -C third_party/opengnm CC=clang AR=llvm-ar lib
make
```

The build expects the OpenOrbis Linux tools in `$OO_PS4_TOOLCHAIN/bin/linux`.

## Output

`build/imgui_prx.prx`

The CI workflow also uploads `imgui-prx` as a downloadable artifact.

## Periodic diagnostics

The PRX appends diagnostic reports to:

`/data/GoldHEN/tmp/imgui_prx_diagnostics.log`

It writes plugin startup/shutdown reports, frame-hook installation status, a first-frame report, a first-draw-data report, and a heartbeat approximately every 60 seconds once the GNM submit-and-flip hook is called. Reports include controller initialization/open/connection status, input validity and read failures, ImGui context, menu state, frame count, display-buffer index, display size, draw-data totals, and renderer status.

**Important:** the GoldHEN hook supplies the game-frame callback, but it does not render the overlay. Diagnostics create `/data/GoldHEN/tmp` if needed; the directory and log still need to be writable. Renderer status remains `NOT_IMPLEMENTED` until the GPU backend is implemented and tested.
