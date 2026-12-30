#include <orbis/libkernel.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// Match the visibility used by GoldHEN's official plugin template.
#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    char g_log_path[160] = {};

    FILE* open_log(const char* mode) {
        if (g_log_path[0] != '\0') {
            FILE* file = fopen(g_log_path, mode);
            if (file != nullptr) return file;
        }

        const char* paths[] = {
            "/data/imgui_prx_diagnostics.txt",
            "/data/GoldHEN/tmp/imgui_prx_diagnostics.txt",
            "/data/GoldHEN/imgui_prx_diagnostics.txt"
        };

        for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
            FILE* file = fopen(paths[i], mode);
            if (file != nullptr) {
                snprintf(g_log_path, sizeof(g_log_path), "%s", paths[i]);
                return file;
            }
        }
        return nullptr;
    }

    void log_line(const char* event) {
        FILE* file = open_log("a");
        if (file == nullptr) return;

        fprintf(file, "time=%lld pid=%d event=%s path=%s\n",
                static_cast<long long>(time(nullptr)),
                static_cast<int>(getpid()),
                event,
                g_log_path);
        fflush(file);
        fclose(file);
    }

    int send_notification(const char* message) {
        OrbisNotificationRequest request = {};
        request.type = NotificationRequest;
        request.unk3 = 0;
        request.useIconImageUri = 1;
        request.targetId = -1;
        snprintf(request.message, sizeof(request.message), "%s", message);
        snprintf(request.iconUri, sizeof(request.iconUri), "%s",
                 "cxml://psnotification/tex_icon_system");
        return sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
    }

    bool start_log() {
        // /data is used by GoldHEN's own frame_logger example. Do not do
        // filesystem work from module_start; GoldHEN's template keeps it empty.
        FILE* file = open_log("w");
        if (file == nullptr) return false;

        fprintf(file, "=== MINIMAL GOLDHEN PRX DIAGNOSTIC ===\n");
        fprintf(file, "time=%lld\npid=%d\npath=%s\n",
                static_cast<long long>(time(nullptr)),
                static_cast<int>(getpid()),
                g_log_path);
        fprintf(file, "event=PLUGIN_LOAD_ENTERED\n");
        fflush(file);
        fclose(file);
        return true;
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "Minimal GoldHEN plugin loading diagnostic";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000101;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;

        const bool log_created = start_log();
        const int notify_result = send_notification(
            log_created
                ? "imgui_prx_diag: GoldHEN plugin_load reached"
                : "imgui_prx_diag: plugin_load reached; log open failed");

        char result[96] = {};
        snprintf(result, sizeof(result), "NOTIFICATION_RESULT=%d", notify_result);
        log_line(result);
        log_line(log_created ? "PLUGIN_LOAD_RETURNING_ZERO" : "PLUGIN_LOAD_LOG_UNAVAILABLE");
        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        log_line("PLUGIN_UNLOAD_ENTERED");
        return 0;
    }

    attr_module_hidden int module_start(size_t args, const void* argp) {
        (void)args;
        (void)argp;
        return 0;
    }

    attr_module_hidden int module_stop(size_t args, const void* argp) {
        (void)args;
        (void)argp;
        return 0;
    }
}
