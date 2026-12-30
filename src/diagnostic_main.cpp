#include <orbis/libkernel.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// GoldHEN plugin lifecycle visibility, matching its official template.
#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    static const char kLogDirectory[] = "/data/GoldHEN/tmp";
    static const char kLogPath[] =
        "/data/GoldHEN/tmp/imgui_prx_diagnostics.txt";
    static const char kLogLine[] =
        "imgui_prx_diag: plugin_load reached; kernel file I/O succeeded\n";

    int send_notification(const char* message) {
        OrbisNotificationRequest request = {};
        request.type = NotificationRequest;
        request.unk3 = 0;
        request.useIconImageUri = 1;
        request.targetId = -1;
        strncpy(request.message, message, sizeof(request.message) - 1);
        strncpy(request.iconUri, "cxml://psnotification/tex_icon_system",
                sizeof(request.iconUri) - 1);
        return sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
    }

    static const char kUnloadPath[] =
        "/data/GoldHEN/tmp/imgui_prx_unload.txt";
    static const char kUnloadLine[] =
        "imgui_prx_diag: plugin_unload reached; clean unload callback executed\\n";

    void create_unload_diagnostic() {
        (void)sceKernelMkdir(kLogDirectory, 0777);
        const int32_t fd = sceKernelOpen(kUnloadPath, 0x200 | 0x001, 0777);
        if (fd < 0) {
            return;
        }

        (void)sceKernelWrite(fd, kUnloadLine, sizeof(kUnloadLine) - 1);
        (void)sceKernelClose(fd);
    }

    // Use the GoldHEN plugin-loader's documented kernel-file API pattern.
    // Do not use fopen/fwrite here: GoldHEN's own plugin_loader source
    // explicitly comments that its fopen write attempt does not work.
    void create_startup_diagnostic() {
        (void)sceKernelMkdir(kLogDirectory, 0777);

        // GoldHEN plugin_loader uses O_CREAT | O_WRONLY (0x200 | 0x001).
        const int32_t fd = sceKernelOpen(kLogPath, 0x200 | 0x001, 0777);
        if (fd < 0) {
            (void)send_notification(
                "imgui_prx_diag: kernel open failed; GTA kept running test");
            return;
        }

        const size_t expected = sizeof(kLogLine) - 1;
        const size_t written = sceKernelWrite(fd, kLogLine, expected);
        const int32_t close_result = sceKernelClose(fd);

        if (written != expected) {
            (void)send_notification(
                "imgui_prx_diag: file opened, but write was incomplete");
        } else if (close_result < 0) {
            (void)send_notification(
                "imgui_prx_diag: line written; file close reported an error");
        } else {
            (void)send_notification(
                "imgui_prx_diag: startup diagnostic written successfully");
        }
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "GoldHEN kernel file diagnostic test";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000103;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;

        // Keep the known-good notification first so we can tell whether
        // plugin_load was reached even if the filesystem operation fails.
        (void)send_notification("imgui_prx_diag: plugin_load reached");
        create_startup_diagnostic();

        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        create_unload_diagnostic();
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
