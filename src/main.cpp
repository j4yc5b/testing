#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "renderer_discovery.h"

// OpenOrbis crtlib.o supplies module_start/module_stop. Its module_start
// walks the ELF init array, so initialize this PRX from a constructor
// instead of defining duplicate module entry points here.

extern "C" __attribute__((constructor)) void PRX_Initialize() {
    if (ImGui::GetCurrentContext() == nullptr) {
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;

    // Initial bootstrap assumes the first logged-in user and first pad.
    ImGui_ImplOrbisPad::Init(1, 0);

    // Collect a passive module/library inventory for renderer research.
    RendererDiscovery::Run(ImGui_ImplOrbisPad::IsConnected());
}
