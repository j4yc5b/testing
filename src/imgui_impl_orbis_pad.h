#pragma once

#include "imgui.h"

#include <stdint.h>

// Minimal OpenOrbis DualShock 4 backend for Dear ImGui.
// Call NewFrame() once per GTA V/menu frame, before ImGui::NewFrame().
namespace ImGui_ImplOrbisPad {
    bool Init(int32_t user_id = 1, int32_t controller_index = 0);
    void Shutdown();
    void NewFrame();
    bool IsConnected();
}
