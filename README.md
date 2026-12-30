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

The exported `PRX_MenuFrame()` function polls the controller, advances ImGui, builds the placeholder window, and calls `ImGui::Render()`.

## Lifecycle and rendering limitations

The initial lifecycle uses user ID `1` and controller index `0`. If the active PS4 account has a different user ID, the caller must pass the correct ID to `ImGui_ImplOrbisPad::Init(user_id, controller_index)`.

The PRX initializes Dear ImGui and the controller backend from its explicit `module_start` handler. The custom PRX CRT routes the module entry point to that handler; `module_stop` shuts down the controller backend and destroys the ImGui context.

A PS4-compatible renderer is still required. The build now compiles the OpenGNM library for OpenOrbis and links its GNM driver dependencies, giving the project a graphics-API foundation. This is not yet a renderer: no command buffer, shaders, render target, GPU submission, or GTA V frame hook is currently implemented. Dear ImGui's standard desktop renderers cannot simply be assumed to work on PS4.

The CPU-side font atlas is built during initialization. A renderer must still upload the atlas and assign a valid texture ID before the font can be displayed.

**Current limitation:** This is still a compile/link bootstrap, not a finished in-game menu. Dear ImGui does not automatically draw to the PS4 screen. OpenGNM is now built as a dependency, but the actual ImGui renderer and GTA V frame integration are not implemented yet. A successful PRX build proves that the module, ImGui core, and controller backend compile and link; it does not prove that the menu is visible in-game or that controller input is being polled every frame.

## Build with GitHub Actions

Push to `main`, `imgui-prx-bootstrap`, or `placeholder-menu-down-x`, or run **Build PS4 ImGui PRX** manually from the Actions tab. The workflow downloads the pinned OpenOrbis v0.5.4 LLVM 18 toolchain, builds OpenGNM at commit `4b295ca54c82c83acf308d1c646a2dfa9ae57350`, downloads Dear ImGui v1.91.9b, builds the PRX, and uploads it as an Actions artifact.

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

It writes a startup report, a first-frame report, a first-draw-data report, and a heartbeat approximately every 60 seconds once `PRX_MenuFrame()` is called. Reports include PRX and controller initialization, controller open/connection status, input validity and read failures, ImGui context, menu state, frame count, display size, draw-data totals, and explicit renderer/shutdown status.

**Important:** diagnostics do not create the GTA V frame callback or graphics renderer. Until the game calls `PRX_MenuFrame()`, only the startup report can be produced. The renderer remains `NOT_IMPLEMENTED`. The GoldHEN tmp directory must already exist and be writable for the log file to be created.
