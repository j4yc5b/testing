#include "imgui_impl_orbis_pad.h"

#include <orbis/Pad.h>
#include <string.h>

namespace {
    int32_t g_pad_handle = -1;
    bool g_connected = false;

    bool Button(const OrbisPadData& pad, uint32_t mask) {
        return (pad.buttons & mask) != 0;
    }

    float StickAxis(uint8_t raw, bool positive) {
        const int value = static_cast<int>(raw) - 128;
        const int directed = positive ? value : -value;
        const int magnitude = directed > 12 ? directed - 12 : 0;
        const float normalized = static_cast<float>(magnitude) / 115.0f;
        return normalized > 1.0f ? 1.0f : normalized;
    }

    void AddButton(ImGuiIO& io, ImGuiKey key, bool down) {
        io.AddKeyEvent(key, down);
    }
}

bool ImGui_ImplOrbisPad::Init(int32_t user_id, int32_t controller_index) {
    if (g_pad_handle >= 0) return true;

    scePadInit();
    g_pad_handle = scePadOpen(user_id, ORBIS_PAD_PORT_TYPE_STANDARD,
                              controller_index, nullptr);
    g_connected = g_pad_handle >= 0;

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    if (g_connected) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    return g_connected;
}

void ImGui_ImplOrbisPad::Shutdown() {
    if (g_pad_handle >= 0) {
        scePadClose(g_pad_handle);
        g_pad_handle = -1;
    }
    g_connected = false;

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    }
}

void ImGui_ImplOrbisPad::NewFrame() {
    if (ImGui::GetCurrentContext() == nullptr) return;

    ImGuiIO& io = ImGui::GetIO();
    if (g_pad_handle < 0) {
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        return;
    }

    OrbisPadData pad;
    memset(&pad, 0, sizeof(pad));

    if (scePadReadState(g_pad_handle, &pad) < 0 || !pad.connected) {
        g_connected = false;
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        return;
    }

    g_connected = true;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;

    AddButton(io, ImGuiKey_GamepadDpadUp, Button(pad, ORBIS_PAD_BUTTON_UP));
    AddButton(io, ImGuiKey_GamepadDpadDown, Button(pad, ORBIS_PAD_BUTTON_DOWN));
    AddButton(io, ImGuiKey_GamepadDpadLeft, Button(pad, ORBIS_PAD_BUTTON_LEFT));
    AddButton(io, ImGuiKey_GamepadDpadRight, Button(pad, ORBIS_PAD_BUTTON_RIGHT));

    AddButton(io, ImGuiKey_GamepadFaceDown, Button(pad, ORBIS_PAD_BUTTON_CROSS));
    AddButton(io, ImGuiKey_GamepadFaceRight, Button(pad, ORBIS_PAD_BUTTON_CIRCLE));
    AddButton(io, ImGuiKey_GamepadFaceLeft, Button(pad, ORBIS_PAD_BUTTON_SQUARE));
    AddButton(io, ImGuiKey_GamepadFaceUp, Button(pad, ORBIS_PAD_BUTTON_TRIANGLE));

    AddButton(io, ImGuiKey_GamepadL1, Button(pad, ORBIS_PAD_BUTTON_L1));
    AddButton(io, ImGuiKey_GamepadR1, Button(pad, ORBIS_PAD_BUTTON_R1));
    AddButton(io, ImGuiKey_GamepadL2, Button(pad, ORBIS_PAD_BUTTON_L2) || pad.analogButtons.l2 > 20);
    AddButton(io, ImGuiKey_GamepadR2, Button(pad, ORBIS_PAD_BUTTON_R2) || pad.analogButtons.r2 > 20);
    AddButton(io, ImGuiKey_GamepadL3, Button(pad, ORBIS_PAD_BUTTON_L3));
    AddButton(io, ImGuiKey_GamepadR3, Button(pad, ORBIS_PAD_BUTTON_R3));
    AddButton(io, ImGuiKey_GamepadStart, Button(pad, ORBIS_PAD_BUTTON_OPTIONS));

    const float left = StickAxis(pad.leftStick.x, false);
    const float right = StickAxis(pad.leftStick.x, true);
    const float up = StickAxis(pad.leftStick.y, false);
    const float down = StickAxis(pad.leftStick.y, true);

    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickLeft, left > 0.0f, left);
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickRight, right > 0.0f, right);
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp, up > 0.0f, up);
    io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickDown, down > 0.0f, down);
}

bool ImGui_ImplOrbisPad::IsConnected() {
    return g_connected;
}
