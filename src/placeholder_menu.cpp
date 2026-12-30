#include "placeholder_menu.h"

#include "imgui.h"

#include <time.h>

// OpenOrbis targets FreeBSD 12. Its CLOCK_MONOTONIC value is 4;
// some SDK header configurations omit the public constant in strict C++ mode.
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 4
#endif

namespace {
    bool g_open = false;
    bool g_open_combo_latched = false;
    bool g_circle_hold_active = false;
    struct timespec g_circle_hold_started = {};

    bool ElapsedAtLeast500Ms(const struct timespec& now) {
        const int64_t seconds =
            static_cast<int64_t>(now.tv_sec) -
            static_cast<int64_t>(g_circle_hold_started.tv_sec);
        const int64_t nanoseconds =
            seconds * 1000000000LL +
            static_cast<int64_t>(now.tv_nsec) -
            static_cast<int64_t>(g_circle_hold_started.tv_nsec);
        return nanoseconds >= 500000000LL;
    }
}

bool PlaceholderMenu::IsOpen() {
    return g_open;
}

void PlaceholderMenu::Draw(const ImGui_ImplOrbisPad::InputState& input) {
    if (input.valid && input.connected) {
        const bool open_chord = input.down && input.cross;

        // Keep the chord latched until a valid sample confirms release.
        // It only opens a closed menu; it never resets an open menu.
        if (open_chord && !g_open_combo_latched) {
            g_open_combo_latched = true;
            if (!g_open) g_open = true;
        }
        if (!input.down || !input.cross) {
            g_open_combo_latched = false;
        }
    }

    // Invalid reads/disconnects cancel the hold. This prevents a stale
    // Circle state from closing the menu after input has been lost.
    if (!input.valid || !input.connected || !input.circle) {
        g_circle_hold_active = false;
    } else if (g_open) {
        struct timespec now = {};
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
            g_circle_hold_active = false;
        } else if (!g_circle_hold_active) {
            g_circle_hold_started = now;
            g_circle_hold_active = true;
        } else if (ElapsedAtLeast500Ms(now)) {
            g_open = false;
            g_circle_hold_active = false;
        }
    } else {
        g_circle_hold_active = false;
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
