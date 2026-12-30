#include <orbis/libkernel.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    static const char kLogDirectory[] = "/data/GoldHEN/tmp";
    static const char kLogPath[] = "/data/GoldHEN/tmp/imgui_prx_diagnostics.txt";
    static const int32_t kOpenCreateWrite = 0x200 | 0x001;
    static const int32_t kOpenAppend = 0x200 | 0x001 | 0x008;
    static const uint32_t kHeartbeatIntervalUs = 2000000;
    static const uint32_t kMaxHeartbeatRecords = 120;

    OrbisPthread g_heartbeat_thread;
    volatile int g_stop_heartbeat = 0;
    int g_heartbeat_thread_started = 0;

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

    bool append_text(const char* line) {
        const int32_t fd = sceKernelOpen(kLogPath, kOpenAppend, 0777);
        if (fd < 0) return false;
        const size_t length = strlen(line);
        const size_t written = sceKernelWrite(fd, line, length);
        const int32_t close_result = sceKernelClose(fd);
        return written == length && close_result >= 0;
    }

    void append_numbered(const char* prefix, uint32_t value, const char* suffix) {
        char line[112];
        size_t used = 0;
        while (prefix[used] && used < sizeof(line) - 1) {
            line[used] = prefix[used];
            ++used;
        }
        char digits[10];
        size_t n = 0;
        do {
            digits[n++] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value && n < sizeof(digits));
        while (n && used < sizeof(line) - 1) line[used++] = digits[--n];
        size_t i = 0;
        while (suffix[i] && used < sizeof(line) - 2) line[used++] = suffix[i++];
        line[used++] = '\n';
        line[used] = '\0';
        (void)append_text(line);
    }

    bool create_startup_diagnostic() {
        (void)sceKernelMkdir(kLogDirectory, 0777);
        const int32_t fd = sceKernelOpen(kLogPath, kOpenCreateWrite, 0777);
        if (fd < 0) {
            (void)send_notification("imgui_prx_diag: startup file open failed");
            return false;
        }

        const char* records[] = {
            "diagnostic: plugin_load entered\n",
            "diagnostic: kernel file open succeeded\n"
        };
        bool ok = true;
        for (size_t i = 0; i < sizeof(records) / sizeof(records[0]); ++i) {
            const size_t len = strlen(records[i]);
            if (sceKernelWrite(fd, records[i], len) != len) ok = false;
        }
        if (sceKernelClose(fd) < 0) ok = false;
        if (!ok) (void)send_notification("imgui_prx_diag: startup write incomplete");
        return ok;
    }

    void* heartbeat_thread(void*) {
        uint32_t count = 0;
        (void)append_text("thread: entered heartbeat routine\n");

        while (__atomic_load_n(&g_stop_heartbeat, __ATOMIC_ACQUIRE) == 0 &&
               count < kMaxHeartbeatRecords) {
            (void)sceKernelUsleep(kHeartbeatIntervalUs);
            if (__atomic_load_n(&g_stop_heartbeat, __ATOMIC_ACQUIRE) != 0) break;

            ++count;
            append_numbered("heartbeat: count=", count, " interval=2s");
        }

        if (count >= kMaxHeartbeatRecords)
            (void)append_text("heartbeat: record limit reached; logger stopping\n");
        else
            (void)append_text("thread: stop flag observed; logger exiting\n");
        return nullptr;
    }

    bool start_heartbeat() {
        __atomic_store_n(&g_stop_heartbeat, 0, __ATOMIC_RELEASE);
        const int32_t result = scePthreadCreate(
            &g_heartbeat_thread, nullptr, heartbeat_thread, nullptr,
            "imgui_prx_diag_hb");
        append_numbered("thread: create result=", static_cast<uint32_t>(result < 0 ? -result : result),
                        result == 0 ? " (success)" : " (nonzero; see sign in notification)");
        if (result != 0) {
            (void)send_notification("imgui_prx_diag: heartbeat thread creation failed");
            return false;
        }
        g_heartbeat_thread_started = 1;
        (void)send_notification("imgui_prx_diag: 2-second diagnostic heartbeat started");
        return true;
    }

    void stop_heartbeat() {
        if (!g_heartbeat_thread_started) return;
        __atomic_store_n(&g_stop_heartbeat, 1, __ATOMIC_RELEASE);
        (void)scePthreadJoin(g_heartbeat_thread, nullptr);
        g_heartbeat_thread_started = 0;
        (void)append_text("lifecycle: heartbeat thread joined\n");
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "Bounded GoldHEN startup and heartbeat diagnostic";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000106;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        (void)send_notification("imgui_prx_diag: plugin_load reached");
        if (!create_startup_diagnostic()) return 0;
        (void)append_text("diagnostic: startup file write completed\n");
        (void)start_heartbeat();
        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        (void)append_text("lifecycle: plugin_unload entered\n");
        stop_heartbeat();
        return 0;
    }

    attr_module_hidden int module_start(size_t args, const void* argp) {
        (void)args; (void)argp;
        return 0;
    }

    attr_module_hidden int module_stop(size_t args, const void* argp) {
        (void)args; (void)argp;
        (void)append_text("lifecycle: module_stop entered\n");
        stop_heartbeat();
        return 0;
    }
}
