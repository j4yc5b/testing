#include <orbis/libkernel.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

// GoldHEN plugin lifecycle visibility, matching its official template.
#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    // Deliberately keep this first-stage test free of file I/O, threads,
    // ImGui, controller calls, hooks, clocks, and heap allocation.
    int send_start_notification() {
        OrbisNotificationRequest request = {};
        request.type = NotificationRequest;
        request.unk3 = 0;
        request.useIconImageUri = 1;
        request.targetId = -1;
        strcpy(request.message, "imgui_prx_diag: plugin_load reached");
        strcpy(request.iconUri, "cxml://psnotification/tex_icon_system");
        return sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "GoldHEN lifecycle notification test";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000102;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;

        // Notification is the only operation in this test.
        // A later diagnostic stage will add logging after this is confirmed.
        (void)send_start_notification();

        // Stage 2: test only basic stdio file creation after the known-good
        // notification. No timestamps, process queries, loops, or threads.
        FILE* log = fopen("/data/imgui_prx_diagnostics.txt", "w");
        if (log) {
            fputs("imgui_prx_diag: plugin_load reached; file I/O succeeded\\n", log);
            fflush(log);
            fclose(log);
        }
        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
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
