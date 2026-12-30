#include "imgui.h"
#include "imgui_impl_orbis_pad.h"

#include <stddef.h>

// PRX lifecycle bootstrap. The renderer/game-frame integration is still
// separate; its frame callback must call ImGui_ImplOrbisPad::NewFrame()
// before ImGui::NewFrame() so controller state reaches Dear ImGui.

extern "C" int module_start(size_t /*argc*/, const void* /*args*/) {
    if (ImGui::GetCurrentContext() == nullptr) {
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;

    // Open the first standard controller for the initial logged-in user.
    // If the title uses a different user ID, pass that ID to Init() instead.
    ImGui_ImplOrbisPad::Init(1, 0);

    return 0;
}

extern "C" int module_stop(size_t /*argc*/, const void* /*args*/) {
    ImGui_ImplOrbisPad::Shutdown();

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui::DestroyContext();
    }

    return 0;
}
