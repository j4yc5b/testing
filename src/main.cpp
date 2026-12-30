#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "placeholder_menu.h"

// OpenOrbis crtlib.o supplies module_start/module_stop. Its module_start
// walks the ELF init array, so initialize this PRX from a constructor
// instead of defining duplicate module entry points here.

extern "C" __attribute__((constructor)) void PRX_Initialize() {
    if (ImGui::GetCurrentContext() == nullptr) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;

    ImGui::StyleColorsDark();
    ImGui_ImplOrbisPad::Init(1, 0);
}

// Call once from the eventual game-frame/render callback.
// This builds ImGui draw data; a renderer still has to submit it to the
// game's graphics API before anything can appear on screen.
extern "C" void PRX_MenuFrame() {
    if (ImGui::GetCurrentContext() == nullptr) return;

    ImGui_ImplOrbisPad::NewFrame();
    ImGui::NewFrame();
    PlaceholderMenu::Draw();
    ImGui::Render();
}
