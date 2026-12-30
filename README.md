# Dear ImGui PS4 PRX

A minimal C++ PRX build project for the PlayStation 4 using the OpenOrbis PS4 Toolchain and Dear ImGui.

## What this currently builds

- Dear ImGui core: `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, and `imgui_widgets.cpp`.
- A minimal PRX lifecycle entry point.
- A final `build/imgui_prx.prx` library using OpenOrbis `create-fself --lib`.

This is a **compile/link bootstrap**, not a finished on-screen menu. Dear ImGui does not ship with a PS4 renderer or controller backend. A compatible renderer, input backend, and frame/presentation integration must be added before anything can be displayed on the console.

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
