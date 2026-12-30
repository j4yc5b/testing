# Dear ImGui GTA V PS4 Menu

A C++ PlayStation 4 PRX project using the OpenOrbis PS4 Toolchain and Dear ImGui. The goal of this project is to build an in-game **GTA V menu for PS4** with Dear ImGui as its user interface.

## Project goal

This repository is intended to become a GTA V menu that can be loaded as a PS4 PRX. Dear ImGui will provide the menu interface: windows, tabs, buttons, toggles, sliders, lists, and other controls. GTA V-specific functionality and game integration are separate pieces of the project and will be added deliberately as the implementation develops.

## Controller input backend

The project now includes an initial OpenOrbis DualShock 4 backend:

- Opens a standard controller with `scePadOpen()` and reads it with `scePadReadState()`.
- Maps the D-pad and left analog stick to Dear ImGui gamepad navigation.
- Maps Cross, Circle, Square, Triangle, L1/R1, L2/R2, L3/R3, and Options to Dear ImGui gamepad keys.
- Exposes `ImGui_ImplOrbisPad::NewFrame()`, which must be called once per rendered menu frame before `ImGui::NewFrame()`.

The placeholder menu is implemented in `src/placeholder_menu.cpp`: hold D-pad Down + Cross to open it, and press Circle to close it. The exported `PRX_MenuFrame()` function polls the controller, advances ImGui, builds the placeholder window, and calls `ImGui::Render()`.

The initial lifecycle uses user ID `1` and controller index `0`. If the active PS4 account has a different user ID, the caller must pass the correct ID to `ImGui_ImplOrbisPad::Init(user_id, controller_index)`.

**Important:** The backend is implemented, but it is not yet connected to a GTA V frame/render callback. The PRX initializes Dear ImGui and the controller backend through a C++ constructor. OpenOrbis `crtlib.o` supplies the actual `module_start`/`module_stop` entry points; the project's source must not redefine them. A future renderer/frame integration must call `ImGui_ImplOrbisPad::NewFrame()` every frame for live input to reach the UI. The stock `crtlib.o` stop stub does not run C++ destructors, so explicit controller/context cleanup still needs a proper unload lifecycle integration.

## Remaining requirements

A PS4-compatible renderer is still required. It must take Dear ImGui's draw data and submit it through a graphics path that works on the PS4 and can be integrated with GTA V's rendering/frame lifecycle. Dear ImGui's standard desktop renderers cannot simply be assumed to work on PS4.

## What this currently builds

- Dear ImGui core: `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, and `imgui_widgets.cpp`.
- The OpenOrbis DualShock 4 input backend in `src/imgui_impl_orbis_pad.cpp`.
- Constructor-based PRX initialization, called by OpenOrbis `crtlib.o` during module startup.
- A final `build/imgui_prx.prx` library using OpenOrbis `create-fself --lib`.

**Current limitation:** This is still a compile/link bootstrap, not a finished in-game menu. Dear ImGui does not automatically draw to the PS4 screen. The renderer and GTA V frame integration are not implemented yet. A successful PRX build will prove that the module, ImGui core, and controller backend compile and link; it will not mean a menu is visible in-game or that controller input is being polled every frame.

## Build with GitHub Actions

Push to `main`, `imgui-prx-bootstrap`, or `placeholder-menu-down-x`, or run **Build PS4 ImGui PRX** manually from the Actions tab. The workflow downloads the pinned OpenOrbis v0.5.4 LLVM 18 toolchain and Dear ImGui v1.91.9b, builds the PRX, and uploads it as an Actions artifact.

## Local build

Install the OpenOrbis PS4 Toolchain and Dear ImGui v1.91.9b, then run:

```sh
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
git clone --depth 1 --branch v1.91.9b https://github.com/ocornut/imgui third_party/imgui
make
```

The build expects the OpenOrbis Linux tools in `$OO_PS4_TOOLCHAIN/bin/linux`.

## Output

`build/imgui_prx.prx`

The CI workflow also uploads `imgui-prx` as a downloadable artifact.


## Periodic diagnostics

The PRX now attempts to append a diagnostic report to
`/data/imgui_prx_diagnostics.log`, falling back to
`/user/data/imgui_prx_diagnostics.log`.

It writes a startup report and, once `PRX_MenuFrame()` is being called,
a heartbeat approximately every 60 seconds. Reports include initialization,
controller connection, ImGui context, menu state, frame count, display size,
and ImGui draw-list totals.

**Important:** this does not create the GTA V frame callback or graphics
renderer. Until the game calls `PRX_MenuFrame()`, only the startup report
can be produced. The renderer is currently reported as
`NOT_IMPLEMENTED`. If neither log path is writable, no file is created.
