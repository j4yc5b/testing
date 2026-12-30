#include "imgui.h"

#include <stddef.h>

// Minimal PRX lifecycle entry points.
// This target proves that Dear ImGui core can be compiled and linked into
// an OpenOrbis PRX. A PS4 platform/input and graphics backend is a separate
// integration step; this bootstrap does not attempt to draw to the screen.

extern "C" int module_start(size_t /*argc*/, const void* /*args*/) {
    if (ImGui::GetCurrentContext() == nullptr) {
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;

    return 0;
}

extern "C" int module_stop(size_t /*argc*/, const void* /*args*/) {
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui::DestroyContext();
    }

    return 0;
}
