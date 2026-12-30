#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "placeholder_menu.h"

#include <stddef.h>
#include <stdio.h>
#include <time.h>

namespace {
    const char* kDiagnosticPath =
        "/data/GoldHEN/tmp/imgui_prx_diagnostics.log";

    time_t g_last_report_time = 0;
    unsigned long long g_frame_count = 0;
    bool g_prx_initialized = false;
    bool g_pad_opened = false;
    bool g_first_frame_reported = false;
    bool g_first_draw_data_reported = false;
    ImGui_ImplOrbisPad::InputState g_last_pad_state = {};

    FILE* OpenDiagnosticLog() {
        return fopen(kDiagnosticPath, "a");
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
        fprintf(file,
                "prx_initialized=%d pad_initialized=%d pad_open=%d pad_connected=%d\n",
                g_prx_initialized ? 1 : 0,
                ImGui_ImplOrbisPad::IsInitialized() ? 1 : 0,
                g_pad_opened ? 1 : 0,
                ImGui_ImplOrbisPad::IsConnected() ? 1 : 0);
        fprintf(file,
                "pad_sample_valid=%d pad_last_error=%d pad_read_failures=%llu\n",
                g_last_pad_state.valid ? 1 : 0,
                g_last_pad_state.last_error,
                static_cast<unsigned long long>(g_last_pad_state.read_failures));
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

        fprintf(file,
                "game_frame_callback_seen=%d renderer=NOT_IMPLEMENTED shutdown_handler=IMPLEMENTED\n",
                g_frame_count > 0 ? 1 : 0);
        fprintf(file, "log_path=%s\n", kDiagnosticPath);
        fflush(file);
        fclose(file);
    }

    void InitializePlugin() {
        if (ImGui::GetCurrentContext() == nullptr) {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
        }

        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1920.0f, 1080.0f);
        io.DeltaTime = 1.0f / 60.0f;

        ImGui::StyleColorsDark();
        g_pad_opened = ImGui_ImplOrbisPad::Init(1, 0);

        // Build the CPU-side font atlas. A renderer must still upload it
        // and assign a valid texture ID before the atlas can be displayed.
        unsigned char* font_pixels = nullptr;
        int font_width = 0;
        int font_height = 0;
        io.Fonts->GetTexDataAsRGBA32(&font_pixels, &font_width, &font_height);

        g_prx_initialized = ImGui::GetCurrentContext() != nullptr;
        g_last_report_time = time(nullptr);
        WriteDiagnostic("MODULE_START");
    }
}

// GoldHEN's PRX CRT calls module_start through the _init entry point.
extern "C" int module_start(size_t args, const void* argp) {
    (void)args;
    (void)argp;

    if (!g_prx_initialized) InitializePlugin();
    return g_prx_initialized ? 0 : -1;
}

// GoldHEN's PRX CRT calls module_stop through the _fini entry point.
extern "C" int module_stop(size_t args, const void* argp) {
    (void)args;
    (void)argp;

    WriteDiagnostic("MODULE_STOP");
    ImGui_ImplOrbisPad::Shutdown();

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui::DestroyContext();
    }

    g_pad_opened = false;
    g_prx_initialized = false;
    return 0;
}

// Call once from a future game-frame/render callback. This builds ImGui
// draw data only; a renderer must still submit it to the game's GPU.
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

    if (!g_first_frame_reported) {
        g_first_frame_reported = true;
        WriteDiagnostic("FIRST_GAME_FRAME_ENTRY");
    }

    g_last_pad_state = ImGui_ImplOrbisPad::NewFrame();
    ImGui::NewFrame();
    PlaceholderMenu::Draw(g_last_pad_state);
    ImGui::Render();
    ++g_frame_count;

    if (!g_first_draw_data_reported) {
        g_first_draw_data_reported = true;
        WriteDiagnostic("FIRST_IMGUI_DRAW_DATA");
    }

    const time_t now = time(nullptr);
    if (g_last_report_time == 0 ||
        difftime(now, g_last_report_time) >= 60.0) {
        WriteDiagnostic("60_SECOND_HEARTBEAT");
        g_last_report_time = now;
    }
}
