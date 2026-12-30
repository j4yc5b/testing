#include "placeholder_menu.h"

#include "imgui.h"

namespace {
    bool g_open = false;
    bool g_open_combo_latched = false;
    float g_circle_hold_time = 0.0f;
}

bool PlaceholderMenu::IsOpen() {
    return g_open;
}

void PlaceholderMenu::Draw() {
    const bool down = ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown);
    const bool cross = ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown);
    const bool open_chord = down && cross;

    // Track the chord until it is released, but only use it to open a
    // closed menu. While open, Down and Cross remain normal navigation keys.
    if (open_chord && !g_open_combo_latched) {
        g_open_combo_latched = true;
        if (!g_open) {
            g_open = true;
        }
    }
    if (!down || !cross) {
        g_open_combo_latched = false;
    }

    // Circle must be held continuously for 500 ms while the menu is open.
    if (g_open && ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight)) {
        g_circle_hold_time += ImGui::GetIO().DeltaTime;
        if (g_circle_hold_time >= 0.5f) {
            g_open = false;
            g_circle_hold_time = 0.0f;
        }
    } else {
        g_circle_hold_time = 0.0f;
    }

    if (!g_open) return;

    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 window_size(460.0f, 300.0f);
    ImGui::SetNextWindowSize(window_size, ImGuiCond_Always);
    ImGui::SetNextWindowPos(
        ImVec2((io.DisplaySize.x - window_size.x) * 0.5f,
               (io.DisplaySize.y - window_size.y) * 0.5f),
        ImGuiCond_Always);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 16.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.035f, 0.045f, 0.065f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, ImVec4(0.055f, 0.075f, 0.11f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(0.08f, 0.13f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(0.25f, 0.72f, 1.0f, 1.0f));

    if (ImGui::Begin("PS4 PLACEHOLDER MENU", nullptr,
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextDisabled("GTA V PS4 1.57");
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextUnformatted("Menu is open.");
        ImGui::Spacing();
        ImGui::BulletText("D-pad Down + X  -  Open when closed");
        ImGui::BulletText("Hold Circle 0.5s - Close");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextDisabled("Placeholder only - no game actions are attached.");
    }
    ImGui::End();

    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
}
