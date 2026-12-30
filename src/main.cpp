#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "placeholder_menu.h"
#include "frame_hook.h"

#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>

namespace {
    const char* kDiagnosticPath =
        "/data/GoldHEN/tmp/imgui_prx_diagnostics.log";

    time_t g_last_report_time = 0;
    unsigned long long g_frame_count = 0;
    bool g_prx_initialized = false;
    bool g_pad_opened = false;
    bool g_first_frame_reported = false;
    bool g_first_draw_data_reported = false;
    uint32_t g_last_display_buffer_index = 0xFFFFFFFFu;
    ImGui_ImplOrbisPad::InputState g_last_pad_state = {};

    FILE* OpenDiagnosticLog() {
        mkdir("/data/GoldHEN/tmp", 0777);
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
                "game_frame_callback_seen=%d frame_hook_active=%d display_buffer_index=%u renderer=NOT_IMPLEMENTED\n",
                g_frame_count > 0 ? 1 : 0,
                PRX_FrameHookIsInstalled() ? 1 : 0,
                g_last_display_buffer_index);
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
        WriteDiagnostic("PLUGIN_INITIALIZED");
    }

    void ShutdownPlugin() {
        if (!g_prx_initialized && ImGui::GetCurrentContext() == nullptr) return;
        WriteDiagnostic("PLUGIN_SHUTDOWN");
        ImGui_ImplOrbisPad::Shutdown();
        if (ImGui::GetCurrentContext() != nullptr) {
            ImGui::DestroyContext();
        }
        g_pad_opened = false;
        g_prx_initialized = false;
    }
}

// GoldHEN's module lifecycle is kept separate from the plugin callbacks.
extern "C" int module_start(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

extern "C" int module_stop(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    PRX_FrameHookRemove();
    ShutdownPlugin();
    return 0;
}

extern "C" {
    __attribute__((visibility("default"))) const char* g_pluginName = "imgui_prx";
    __attribute__((visibility("default"))) const char* g_pluginDesc = "Dear ImGui frame integration test";
    __attribute__((visibility("default"))) const char* g_pluginAuth = "project";
    __attribute__((visibility("default"))) uint32_t g_pluginVersion = 0x00000100;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    if (!g_prx_initialized) InitializePlugin();
    if (!g_prx_initialized) {
        WriteDiagnostic("PLUGIN_LOAD_INIT_FAILED");
        return -1;
    }
    if (!PRX_FrameHookInstall()) {
        WriteDiagnostic("FRAME_HOOK_INSTALL_FAILED");
        return -1;
    }
    WriteDiagnostic("PLUGIN_LOAD_FRAME_HOOK_INSTALLED");
    return 0;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    PRX_FrameHookRemove();
    ShutdownPlugin();
    return 0;
}

// Call once from a future game-frame/render callback. This builds ImGui
// draw data only; a renderer must still submit it to the game's GPU.
extern "C" void PRX_MenuFrame(uint32_t display_buffer_index) {
    g_last_display_buffer_index = display_buffer_index;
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
