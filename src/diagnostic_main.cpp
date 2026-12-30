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

    // FreeBSD/OpenOrbis open(2) flags:
    // O_WRONLY=0x001, O_CREAT=0x200, O_APPEND=0x008.
    static const int32_t kOpenCreateWrite = 0x200 | 0x001;
    static const int32_t kOpenAppend = 0x200 | 0x001 | 0x008;

    OrbisPthread g_heartbeat_thread;
    int g_heartbeat_thread_started = 0;
    volatile int g_stop_heartbeat = 0;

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

    // Use the GoldHEN plugin-loader's kernel-file API pattern.
    // Do not use fopen/fwrite here: the loader source documents problems
    // with its fopen write attempt.
    bool create_startup_diagnostic() {
        (void)sceKernelMkdir(kLogDirectory, 0777);

        const int32_t fd = sceKernelOpen(kLogPath, kOpenCreateWrite, 0777);
        if (fd < 0) {
            (void)send_notification(
                "imgui_prx_diag: kernel open failed; startup log not written");
            return false;
        }

        const size_t expected = sizeof(kLogLine) - 1;
        const size_t written = sceKernelWrite(fd, kLogLine, expected);
        const int32_t close_result = sceKernelClose(fd);

        if (written != expected || close_result < 0) {
            (void)send_notification(
                "imgui_prx_diag: startup file write/close was incomplete");
            return false;
        }

        (void)send_notification(
            "imgui_prx_diag: startup diagnostic written successfully");
        return true;
    }

    // Append a small counter-only record. No game memory, controller input,
    // rendering, hooks, clocks, or dynamic allocation are involved.
    void write_heartbeat(uint32_t count) {
        char line[64];
        const char prefix[] = "heartbeat: count=";
        size_t used = sizeof(prefix) - 1;

        memcpy(line, prefix, used);

        char digits[10];
        size_t digit_count = 0;
        do {
            digits[digit_count++] = static_cast<char>('0' + (count % 10));
            count /= 10;
        } while (count != 0 && digit_count < sizeof(digits));

        while (digit_count > 0) {
            line[used++] = digits[--digit_count];
        }
        line[used++] = '\n';

        const int32_t fd = sceKernelOpen(kLogPath, kOpenAppend, 0777);
        if (fd < 0) {
            return;
        }

        (void)sceKernelWrite(fd, line, used);
        (void)sceKernelClose(fd);
    }

    void* heartbeat_thread(void*) {
        uint32_t count = 0;

        while (__atomic_load_n(&g_stop_heartbeat, __ATOMIC_ACQUIRE) == 0) {
            // 10,000,000 microseconds = 10 seconds.
            (void)sceKernelUsleep(10000000);

            if (__atomic_load_n(&g_stop_heartbeat, __ATOMIC_ACQUIRE) != 0) {
                break;
            }

            write_heartbeat(++count);
        }

        return nullptr;
    }

    bool start_heartbeat() {
        __atomic_store_n(&g_stop_heartbeat, 0, __ATOMIC_RELEASE);

        const int32_t result = scePthreadCreate(
            &g_heartbeat_thread, nullptr, heartbeat_thread, nullptr,
            "imgui_prx_diag_hb");

        if (result != 0) {
            (void)send_notification(
                "imgui_prx_diag: heartbeat thread creation failed");
            return false;
        }

        g_heartbeat_thread_started = 1;
        (void)send_notification(
            "imgui_prx_diag: 10-second heartbeat started");
        return true;
    }

    void stop_heartbeat() {
        if (!g_heartbeat_thread_started) {
            return;
        }

        __atomic_store_n(&g_stop_heartbeat, 1, __ATOMIC_RELEASE);
        (void)scePthreadJoin(g_heartbeat_thread, nullptr);
        g_heartbeat_thread_started = 0;
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "GoldHEN kernel file heartbeat diagnostic";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000104;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;

        // Preserve the known-good startup notification and file operation.
        (void)send_notification("imgui_prx_diag: plugin_load reached");

        if (create_startup_diagnostic()) {
            (void)start_heartbeat();
        }

        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        stop_heartbeat();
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
        stop_heartbeat();
        return 0;
    }
}
