#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "placeholder_menu.h"
#include "frame_hook.h"

#include <orbis/libkernel.h>
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

namespace {
    // /data is the established writable plugin-data location used by
    // GoldHEN's own frame_logger example. Prefer it before optional folders.
    const char* kPrimaryDiagnosticPath =
        "/data/imgui_prx_diagnostics.log";
    const char* kFallbackDiagnosticPath =
        "/data/GoldHEN/tmp/imgui_prx_diagnostics.log";
    const char* kRootFallbackDiagnosticPath =
        "/data/GoldHEN/imgui_prx_diagnostics.log";

    char g_active_diagnostic_path[160] = {};
    pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
    pthread_t g_diagnostic_thread = {};
    volatile int g_diagnostic_thread_running = 0;
    bool g_diagnostic_thread_started = false;
    volatile int g_diagnostic_stage = 0;

    time_t g_last_report_time = 0;
    unsigned long long g_frame_count = 0;
    bool g_prx_initialized = false;
    bool g_pad_opened = false;
    bool g_first_frame_reported = false;
    bool g_first_draw_data_reported = false;
    uint32_t g_last_display_buffer_index = 0xFFFFFFFFu;
    ImGui_ImplOrbisPad::InputState g_last_pad_state = {};

    void SendPluginNotification(const char* message) {
        // Match GoldHEN_Plugins_Repository/common/plugin_common.c NotifyStatic:
        // NotificationRequest + targetId=-1 + system icon URI.
        OrbisNotificationRequest request = {};
        request.type = NotificationRequest;
        request.unk3 = 0;
        request.useIconImageUri = 1;
        request.targetId = -1;
        snprintf(request.message, sizeof(request.message), "%s", message);
        snprintf(request.iconUri, sizeof(request.iconUri), "%s",
                 "cxml://psnotification/tex_icon_system");
        sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
    }

    void MakeDiagnosticDirectories() {
        // GoldHEN SDK examples use sceKernelMkdir for plugin data folders.
        (void)sceKernelMkdir("/data/GoldHEN", 0777);
        (void)sceKernelMkdir("/data/GoldHEN/tmp", 0777);
    }

    FILE* OpenDiagnosticLog() {
        if (g_active_diagnostic_path[0] == '\0') return nullptr;
        return fopen(g_active_diagnostic_path, "a");
    }

    bool StartDiagnosticSession() {
        pthread_mutex_lock(&g_log_mutex);

        MakeDiagnosticDirectories();
        FILE* file = fopen(kPrimaryDiagnosticPath, "w");
        if (file != nullptr) {
            snprintf(g_active_diagnostic_path, sizeof(g_active_diagnostic_path),
                     "%s", kPrimaryDiagnosticPath);
        } else {
            file = fopen(kFallbackDiagnosticPath, "w");
            if (file != nullptr) {
                snprintf(g_active_diagnostic_path, sizeof(g_active_diagnostic_path),
                         "%s", kFallbackDiagnosticPath);
            } else {
                file = fopen(kRootFallbackDiagnosticPath, "w");
                if (file != nullptr) {
                    snprintf(g_active_diagnostic_path, sizeof(g_active_diagnostic_path),
                             "%s", kRootFallbackDiagnosticPath);
                }
            }
        }

        const bool created = file != nullptr;
        if (created) {
            fprintf(file, "=== IMGUI PRX SESSION START ===\n");
            fprintf(file, "time=%lld\n", static_cast<long long>(time(nullptr)));
            fprintf(file, "pid=%d\n", static_cast<int>(getpid()));
            fprintf(file, "log_path=%s\n", g_active_diagnostic_path);
            fprintf(file, "stage=module_start_entered\n");
            fflush(file);
            fclose(file);
        }

        pthread_mutex_unlock(&g_log_mutex);
        return created;
    }

    void WriteDiagnostic(const char* reason) {
        pthread_mutex_lock(&g_log_mutex);
        FILE* file = OpenDiagnosticLog();
        if (file == nullptr) {
            pthread_mutex_unlock(&g_log_mutex);
            return;
        }

        const time_t now = time(nullptr);
        const bool has_context = ImGui::GetCurrentContext() != nullptr;
        const ImDrawData* draw_data =
            has_context ? ImGui::GetDrawData() : nullptr;

        fprintf(file, "\n=== IMGUI PRX DIAGNOSTIC ===\n");
        fprintf(file, "time=%lld reason=%s stage=%d\n",
                static_cast<long long>(now), reason,
                __atomic_load_n(&g_diagnostic_stage, __ATOMIC_RELAXED));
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
                __atomic_load_n(&g_frame_count, __ATOMIC_RELAXED));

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
                __atomic_load_n(&g_frame_count, __ATOMIC_RELAXED) > 0 ? 1 : 0,
                PRX_FrameHookIsInstalled() ? 1 : 0,
                g_last_display_buffer_index);
        fprintf(file, "log_path=%s\n", g_active_diagnostic_path);
        fflush(file);
        fclose(file);
        pthread_mutex_unlock(&g_log_mutex);
    }

    void* DiagnosticWorker(void*) {
        while (__atomic_load_n(&g_diagnostic_thread_running, __ATOMIC_ACQUIRE)) {
            sleep(5);
            if (!__atomic_load_n(&g_diagnostic_thread_running, __ATOMIC_ACQUIRE))
                break;

            pthread_mutex_lock(&g_log_mutex);
            FILE* file = OpenDiagnosticLog();
            if (file != nullptr) {
                fprintf(file,
                        "HEARTBEAT time=%lld stage=%d frames=%llu hook=%d\n",
                        static_cast<long long>(time(nullptr)),
                        __atomic_load_n(&g_diagnostic_stage, __ATOMIC_RELAXED),
                        __atomic_load_n(&g_frame_count, __ATOMIC_RELAXED),
                        PRX_FrameHookIsInstalled() ? 1 : 0);
                fflush(file);
                fclose(file);
            }
            pthread_mutex_unlock(&g_log_mutex);
        }
        return nullptr;
    }

    void StartDiagnosticWorker() {
        __atomic_store_n(&g_diagnostic_thread_running, 1, __ATOMIC_RELEASE);
        const int result = pthread_create(
            &g_diagnostic_thread, nullptr, DiagnosticWorker, nullptr);
        if (result == 0) {
            g_diagnostic_thread_started = true;
            WriteDiagnostic("DIAGNOSTIC_WORKER_STARTED");
        } else {
            __atomic_store_n(&g_diagnostic_thread_running, 0, __ATOMIC_RELEASE);
            WriteDiagnostic("DIAGNOSTIC_WORKER_START_FAILED");
        }
    }

    void StopDiagnosticWorker() {
        if (!g_diagnostic_thread_started) return;
        __atomic_store_n(&g_diagnostic_thread_running, 0, __ATOMIC_RELEASE);
        pthread_join(g_diagnostic_thread, nullptr);
        g_diagnostic_thread_started = false;
        WriteDiagnostic("DIAGNOSTIC_WORKER_STOPPED");
    }

    void InitializePlugin() {
        __atomic_store_n(&g_diagnostic_stage, 2, __ATOMIC_RELEASE);
        WriteDiagnostic("IMGUI_CONTEXT_CREATE_BEGIN");
        if (ImGui::GetCurrentContext() == nullptr) {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
        }
        WriteDiagnostic("IMGUI_CONTEXT_CREATE_COMPLETE");

        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1920.0f, 1080.0f);
        io.DeltaTime = 1.0f / 60.0f;
        ImGui::StyleColorsDark();

        WriteDiagnostic("CONTROLLER_INIT_BEGIN");
        g_pad_opened = ImGui_ImplOrbisPad::Init(1, 0);
        WriteDiagnostic("CONTROLLER_INIT_COMPLETE");

        unsigned char* font_pixels = nullptr;
        int font_width = 0;
        int font_height = 0;
        io.Fonts->GetTexDataAsRGBA32(&font_pixels, &font_width, &font_height);

        g_prx_initialized = ImGui::GetCurrentContext() != nullptr;
        g_last_report_time = time(nullptr);
        __atomic_store_n(&g_diagnostic_stage, 5, __ATOMIC_RELEASE);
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

extern "C" int module_start(size_t args, const void* argp) {
    (void)args;
    (void)argp;

    // Earliest PRX lifecycle checkpoint: this runs before GoldHEN's
    // plugin_load callback when the module is actually loaded.
    const bool log_started = StartDiagnosticSession();
    SendPluginNotification(log_started
        ? "imgui_prx: module loaded; startup checkpoint recorded"
        : "imgui_prx: module loaded; diagnostic file could not be opened");
    if (log_started) {
        WriteDiagnostic("MODULE_START_ENTERED");
    }
    return 0;
}

extern "C" int module_stop(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    PRX_FrameHookRemove();
    StopDiagnosticWorker();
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

    // Reuse the file created by module_start; only create it here if the
    // loader entered plugin_load without the normal module_start callback.
    bool log_started = g_active_diagnostic_path[0] != '\0';
    if (!log_started) {
        log_started = StartDiagnosticSession();
    }
    SendPluginNotification(log_started
        ? "imgui_prx: GoldHEN plugin_load entered"
        : "imgui_prx: plugin_load entered; diagnostic file unavailable");
    if (!log_started) {
        return -1;
    }

    __atomic_store_n(&g_diagnostic_stage, 1, __ATOMIC_RELEASE);
    WriteDiagnostic("PLUGIN_LOAD_ENTERED");
    StartDiagnosticWorker();

    if (!g_prx_initialized) InitializePlugin();
    if (!g_prx_initialized) {
        __atomic_store_n(&g_diagnostic_stage, 8, __ATOMIC_RELEASE);
        WriteDiagnostic("PLUGIN_LOAD_INIT_FAILED");
        StopDiagnosticWorker();
        ShutdownPlugin();
        SendPluginNotification("imgui_prx: initialization failed; check diagnostic log");
        return -1;
    }

    __atomic_store_n(&g_diagnostic_stage, 6, __ATOMIC_RELEASE);
    WriteDiagnostic("FRAME_HOOK_INSTALL_BEGIN");
    SendPluginNotification("imgui_prx: initialized; installing frame callback");

    if (!PRX_FrameHookInstall()) {
        __atomic_store_n(&g_diagnostic_stage, 9, __ATOMIC_RELEASE);
        WriteDiagnostic("FRAME_HOOK_INSTALL_FAILED");
        StopDiagnosticWorker();
        ShutdownPlugin();
        SendPluginNotification("imgui_prx: frame callback install failed");
        return -1;
    }

    __atomic_store_n(&g_diagnostic_stage, 7, __ATOMIC_RELEASE);
    WriteDiagnostic("PLUGIN_LOAD_FRAME_HOOK_INSTALLED");
    SendPluginNotification("imgui_prx: active; diagnostic logging running");
    return 0;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    PRX_FrameHookRemove();
    StopDiagnosticWorker();
    WriteDiagnostic("PLUGIN_UNLOAD_ENTERED");
    ShutdownPlugin();
    return 0;
}

extern "C" void PRX_MenuFrame(uint32_t display_buffer_index) {
    g_last_display_buffer_index = display_buffer_index;
    if (ImGui::GetCurrentContext() == nullptr) {
        const time_t now = time(nullptr);
        if (g_last_report_time == 0 ||
            difftime(now, g_last_report_time) >= 30.0) {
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
    __atomic_add_fetch(&g_frame_count, 1ULL, __ATOMIC_RELAXED);

    if (!g_first_draw_data_reported) {
        g_first_draw_data_reported = true;
        WriteDiagnostic("FIRST_IMGUI_DRAW_DATA");
    }

    const time_t now = time(nullptr);
    if (g_last_report_time == 0 ||
        difftime(now, g_last_report_time) >= 30.0) {
        WriteDiagnostic("FRAME_CALLBACK_HEARTBEAT");
        g_last_report_time = now;
    }
}
