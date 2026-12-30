#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "placeholder_menu.h"

#include <stdio.h>
#include <time.h>

// OpenOrbis crtlib.o supplies module_start/module_stop. Its module_start
// walks the ELF init array, so initialize this PRX from a constructor
// instead of defining duplicate module entry points here.

namespace {
    const char* kDiagnosticPaths[] = {
        "/data/imgui_prx_diagnostics.log",
        "/user/data/imgui_prx_diagnostics.log"
    };

    time_t g_last_report_time = 0;
    unsigned long long g_frame_count = 0;
    bool g_prx_initialized = false;
    bool g_pad_initialized = false;
    const char* g_log_path = nullptr;

    FILE* OpenDiagnosticLog() {
        for (unsigned int i = 0;
             i < sizeof(kDiagnosticPaths) / sizeof(kDiagnosticPaths[0]); ++i) {
            FILE* file = fopen(kDiagnosticPaths[i], "a");
            if (file != nullptr) {
                g_log_path = kDiagnosticPaths[i];
                return file;
            }
        }
        return nullptr;
    }

    void WriteDiagnostic(const char* reason) {
        FILE* file = OpenDiagnosticLog();
        if (file == nullptr) return;

        const time_t now = time(nullptr);
        const bool has_context = ImGui::GetCurrentContext() != nullptr;
        const ImDrawData* draw_data =
            has_context ? ImGui::GetDrawData() : nullptr;

        fprintf(file, "\n=== IMGUI PRX DIAGNOSTIC ===\n");
        fprintf(file, "time=%lld reason=%s\n",
                static_cast<long long>(now), reason);
        fprintf(file, "prx_initialized=%d pad_initialized=%d pad_connected=%d\n",
                g_prx_initialized ? 1 : 0,
                g_pad_initialized ? 1 : 0,
                ImGui_ImplOrbisPad::IsConnected() ? 1 : 0);
        fprintf(file, "imgui_context=%d menu_open=%d frames=%llu\n",
                has_context ? 1 : 0,
                (has_context && PlaceholderMenu::IsOpen()) ? 1 : 0,
                g_frame_count);

        if (has_context) {
            const ImGuiIO& io = ImGui::GetIO();
            fprintf(file, "display=%.0fx%.0f delta_time=%.6f\n",
                    io.DisplaySize.x, io.DisplaySize.y, io.DeltaTime);
        } else {
            fprintf(file, "display=unavailable\n");
        }

        if (draw_data != nullptr) {
            fprintf(file,
                    "draw_data_valid=%d cmd_lists=%d vertices=%d indices=%d\n",
                    draw_data->Valid ? 1 : 0,
                    draw_data->CmdListsCount,
                    draw_data->TotalVtxCount,
                    draw_data->TotalIdxCount);
        } else {
            fprintf(file, "draw_data=unavailable\n");
        }

        // This project currently generates ImGui draw data but has no
        // GTA V frame hook or graphics renderer connected yet.
        fprintf(file, "game_frame_callback_seen=%d renderer=NOT_IMPLEMENTED\n",
                g_frame_count > 0 ? 1 : 0);
        fprintf(file, "log_path=%s\n", g_log_path ? g_log_path : "unknown");
        fflush(file);
        fclose(file);
    }
}

extern "C" __attribute__((constructor)) void PRX_Initialize() {
    if (ImGui::GetCurrentContext() == nullptr) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;

    ImGui::StyleColorsDark();
    g_pad_initialized = ImGui_ImplOrbisPad::Init(1, 0);
    g_prx_initialized = ImGui::GetCurrentContext() != nullptr;
    g_last_report_time = time(nullptr);
    WriteDiagnostic("PRX_INITIALIZED");
}

// Call once from the eventual game-frame/render callback.
// This builds ImGui draw data; a renderer still has to submit it to the
// game's graphics API before anything can appear on screen.
extern "C" void PRX_MenuFrame() {
    if (ImGui::GetCurrentContext() == nullptr) {
        const time_t now = time(nullptr);
        if (g_last_report_time == 0 ||
            difftime(now, g_last_report_time) >= 60.0) {
            WriteDiagnostic("IMGUI_CONTEXT_MISSING");
            g_last_report_time = now;
        }
        return;
    }

    ImGui_ImplOrbisPad::NewFrame();
    ImGui::NewFrame();
    PlaceholderMenu::Draw();
    ImGui::Render();
    ++g_frame_count;

    const time_t now = time(nullptr);
    if (g_last_report_time == 0 ||
        difftime(now, g_last_report_time) >= 60.0) {
        WriteDiagnostic("60_SECOND_HEARTBEAT");
        g_last_report_time = now;
    }
}
