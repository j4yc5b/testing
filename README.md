# Dear ImGui GTA V PS4 Menu

A C++ PlayStation 4 PRX project using the OpenOrbis PS4 Toolchain and Dear ImGui. The goal of this project is to build an in-game **GTA V menu for PS4** with Dear ImGui as its user interface.

## Project goal

This repository is intended to become a GTA V menu that can be loaded as a PS4 PRX. Dear ImGui will provide the menu interface: windows, tabs, buttons, toggles, sliders, lists, and other controls. GTA V-specific functionality and game integration are separate pieces of the project and will be added deliberately as the implementation develops.

The immediate milestone is a reliable PRX build pipeline. After that, the project needs a PS4-compatible rendering backend, controller/input handling, and integration with the game's rendering/frame lifecycle before the ImGui interface can appear in GTA V.

## Remaining requirements

**A PS4-compatible renderer and controller backend are still needed.** The renderer must take Dear ImGui's draw data and submit it through a graphics path that works on the PS4 and can be integrated with GTA V's frame/presentation lifecycle. The controller backend must translate supported PS4 controller input into Dear ImGui input events so the menu can be navigated with the DualShock 4. These are separate implementation tasks; Dear ImGui's standard desktop backends cannot simply be assumed to work on PS4.

## What this currently builds

- Dear ImGui core: `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, and `imgui_widgets.cpp`.
- A minimal PRX lifecycle entry point.
- A final `build/imgui_prx.prx` library using OpenOrbis `create-fself --lib`.

**Current limitation:** This is a compile/link bootstrap, not a finished in-game menu. Dear ImGui is a user-interface library; it does not automatically draw to the PS4 screen. Its platform and renderer backends are responsible for input and converting ImGui's draw data into graphics commands. The standard backends target other platforms and graphics APIs, so this project will need a PS4-compatible backend and a safe integration with GTA V's frame/presentation flow. Until those parts exist, a successful PRX build only proves that the module and ImGui core compile and link—it does not mean a menu will be visible in-game.

## Build with GitHub Actions

Push to `main` or `imgui-prx-bootstrap`, or run **Build PS4 ImGui PRX** manually from the Actions tab. The workflow downloads the pinned OpenOrbis v0.5.4 LLVM 18 toolchain and Dear ImGui v1.91.9b, builds the PRX, and uploads it as an Actions artifact.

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
