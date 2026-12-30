#include "imgui_impl_orbis_pad.h"

#include <orbis/Pad.h>
#include <string.h>

namespace {
    int32_t g_pad_handle = -1;
    bool g_pad_initialized = false;
    bool g_connected = false;
    int32_t g_last_error = 0;
    uint64_t g_read_failures = 0;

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

    void ClearGamepadState(ImGuiIO& io) {
        AddButton(io, ImGuiKey_GamepadDpadUp, false);
        AddButton(io, ImGuiKey_GamepadDpadDown, false);
        AddButton(io, ImGuiKey_GamepadDpadLeft, false);
        AddButton(io, ImGuiKey_GamepadDpadRight, false);
        AddButton(io, ImGuiKey_GamepadFaceDown, false);
        AddButton(io, ImGuiKey_GamepadFaceRight, false);
        AddButton(io, ImGuiKey_GamepadFaceLeft, false);
        AddButton(io, ImGuiKey_GamepadFaceUp, false);
        AddButton(io, ImGuiKey_GamepadL1, false);
        AddButton(io, ImGuiKey_GamepadR1, false);
        AddButton(io, ImGuiKey_GamepadL2, false);
        AddButton(io, ImGuiKey_GamepadR2, false);
        AddButton(io, ImGuiKey_GamepadL3, false);
        AddButton(io, ImGuiKey_GamepadR3, false);
        AddButton(io, ImGuiKey_GamepadStart, false);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickLeft, false, 0.0f);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickRight, false, 0.0f);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp, false, 0.0f);
        io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickDown, false, 0.0f);
    }
}

bool ImGui_ImplOrbisPad::Init(int32_t user_id, int32_t controller_index) {
    if (g_pad_handle >= 0) return true;

    // OpenOrbis exposes scePadInit() but no matching scePadTerminate().
    // Initialize the subsystem once and reuse it across plugin reloads.
    if (!g_pad_initialized) {
        const int32_t init_result = scePadInit();
        if (init_result < 0) {
            g_connected = false;
            g_last_error = init_result;
            return false;
        }
        g_pad_initialized = true;
    }

    g_pad_handle = scePadOpen(user_id, ORBIS_PAD_PORT_TYPE_STANDARD,
                              controller_index, nullptr);
    g_connected = false;
    g_last_error = g_pad_handle < 0 ? g_pad_handle : 0;

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    if (g_pad_handle >= 0) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    else io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    return g_pad_handle >= 0;
}

void ImGui_ImplOrbisPad::Shutdown() {
    if (g_pad_handle >= 0) {
        scePadClose(g_pad_handle);
        g_pad_handle = -1;
    }
    g_connected = false;

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        ClearGamepadState(io);
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    }
}

ImGui_ImplOrbisPad::InputState ImGui_ImplOrbisPad::NewFrame() {
    InputState state = {};
    state.last_error = g_last_error;
    state.read_failures = g_read_failures;

    if (ImGui::GetCurrentContext() == nullptr) return state;

    ImGuiIO& io = ImGui::GetIO();
    if (g_pad_handle < 0) {
        g_connected = false;
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        ClearGamepadState(io);
        state.last_error = g_last_error;
        state.read_failures = g_read_failures;
        return state;
    }

    OrbisPadData pad;
    memset(&pad, 0, sizeof(pad));

    const int32_t read_result = scePadReadState(g_pad_handle, &pad);
    if (read_result < 0 || !pad.connected) {
        g_connected = false;
        ++g_read_failures;
        g_last_error = read_result < 0 ? read_result : -1;
        io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
        ClearGamepadState(io);
        state.last_error = g_last_error;
        state.read_failures = g_read_failures;
        return state;
    }

    g_connected = true;
    g_last_error = 0;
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

    state.valid = true;
    state.connected = true;
    state.down = Button(pad, ORBIS_PAD_BUTTON_DOWN);
    state.cross = Button(pad, ORBIS_PAD_BUTTON_CROSS);
    state.circle = Button(pad, ORBIS_PAD_BUTTON_CIRCLE);
    state.last_error = 0;
    state.read_failures = g_read_failures;
    return state;
}

bool ImGui_ImplOrbisPad::IsInitialized() {
    return g_pad_initialized;
}

bool ImGui_ImplOrbisPad::IsOpen() {
    return g_pad_handle >= 0;
}

bool ImGui_ImplOrbisPad::IsConnected() {
    return g_connected;
}
