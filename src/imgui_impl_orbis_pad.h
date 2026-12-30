#pragma once

#include "imgui.h"

#include <stdint.h>

// Minimal OpenOrbis DualShock 4 backend for Dear ImGui.
// Call NewFrame() once per GTA V/menu frame, before ImGui::NewFrame().
namespace ImGui_ImplOrbisPad {
    struct InputState {
        bool valid;
        bool connected;
        bool down;
        bool cross;
        bool circle;
        int32_t last_error;
        uint64_t read_failures;
    };

    bool Init(int32_t user_id = 1, int32_t controller_index = 0);
    void Shutdown();
    InputState NewFrame();
    bool IsInitialized();
    bool IsOpen();
    bool IsConnected();
}
