#include <orbis/libkernel.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    static const char kDir[] = "/data/GoldHEN/tmp";
    static const char kPath[] = "/data/GoldHEN/tmp/imgui_prx_diagnostics.txt";
    static const int32_t kOpenCreateWrite = 0x200 | 0x001 | 0x400;
    static const int32_t kOpenAppend = 0x200 | 0x001 | 0x008;
    static const uint32_t kIntervalUs = 2000000;
    static const uint32_t kMaxSamples = 120;

    OrbisPthread g_thread;
    volatile int g_stop = 0;
    int g_thread_started = 0;

    int send_notification(const char* message) {
        OrbisNotificationRequest req = {};
        req.type = NotificationRequest;
        req.unk3 = 0;
        req.useIconImageUri = 1;
        req.targetId = -1;
        strncpy(req.message, message, sizeof(req.message) - 1);
        strncpy(req.iconUri, "cxml://psnotification/tex_icon_system",
                sizeof(req.iconUri) - 1);
        return sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    }

    void add_text(char* out, size_t cap, size_t& used, const char* value) {
        while (*value && used + 1 < cap) out[used++] = *value++;
        out[used] = '\0';
    }

    void add_u32(char* out, size_t cap, size_t& used, uint32_t value) {
        char digits[10];
        size_t n = 0;
        do {
            digits[n++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value && n < sizeof(digits));
        while (n && used + 1 < cap) out[used++] = digits[--n];
        out[used] = '\0';
    }

    void add_i32(char* out, size_t cap, size_t& used, int32_t value) {
        if (value < 0) {
            add_text(out, cap, used, "-");
            add_u32(out, cap, used, static_cast<uint32_t>(-(static_cast<int64_t>(value))));
        } else {
            add_u32(out, cap, used, static_cast<uint32_t>(value));
        }
    }

    bool append_text(const char* line, int32_t* open_out = nullptr,
                     int32_t* close_out = nullptr, uint32_t* bytes_out = nullptr) {
        const int32_t fd = sceKernelOpen(kPath, kOpenAppend, 0777);
        if (open_out) *open_out = fd;
        if (fd < 0) return false;
        const size_t len = strlen(line);
        const size_t written = sceKernelWrite(fd, line, len);
        const int32_t close_rc = sceKernelClose(fd);
        if (close_out) *close_out = close_rc;
        if (bytes_out) *bytes_out = static_cast<uint32_t>(written);
        return written == len && close_rc >= 0;
    }

    bool startup_log(int32_t argc) {
        const int32_t mkdir_rc = sceKernelMkdir(kDir, 0777);
        const int32_t fd = sceKernelOpen(kPath, kOpenCreateWrite, 0777);
        if (fd < 0) {
            (void)send_notification("diagnostic: startup log open failed");
            return false;
        }

        char line[160];
        size_t used = 0;
        line[0] = '\0';
        add_text(line, sizeof(line), used, "startup: plugin_load=entered argc=");
        add_i32(line, sizeof(line), used, argc);
        add_text(line, sizeof(line), used, " mkdir_rc=");
        add_i32(line, sizeof(line), used, mkdir_rc);
        add_text(line, sizeof(line), used, " open_rc=");
        add_i32(line, sizeof(line), used, fd);
        add_text(line, sizeof(line), used, "\n");

        const size_t expected = strlen(line);
        const size_t written = sceKernelWrite(fd, line, expected);
        const int32_t close_rc = sceKernelClose(fd);

        char result[128];
        used = 0;
        result[0] = '\0';
        add_text(result, sizeof(result), used, "startup: write_bytes=");
        add_u32(result, sizeof(result), used, static_cast<uint32_t>(written));
        add_text(result, sizeof(result), used, " expected=");
        add_u32(result, sizeof(result), used, static_cast<uint32_t>(expected));
        add_text(result, sizeof(result), used, " close_rc=");
        add_i32(result, sizeof(result), used, close_rc);
        add_text(result, sizeof(result), used, "\n");
        (void)append_text(result);

        return written == expected && close_rc >= 0;
    }

    bool log_sample(uint32_t tick, int32_t sleep_rc, uint32_t prior_ok,
                    uint32_t prior_fail) {
        char line[160];
        size_t used = 0;
        line[0] = '\0';
        add_text(line, sizeof(line), used, "sample: tick=");
        add_u32(line, sizeof(line), used, tick);
        add_text(line, sizeof(line), used, " sleep_rc=");
        add_i32(line, sizeof(line), used, sleep_rc);
        add_text(line, sizeof(line), used, " previous_log_ok=");
        add_u32(line, sizeof(line), used, prior_ok);
        add_text(line, sizeof(line), used, " previous_log_fail=");
        add_u32(line, sizeof(line), used, prior_fail);
        add_text(line, sizeof(line), used, "\n");

        int32_t open_rc = -999;
        int32_t close_rc = -999;
        uint32_t bytes = 0;
        const bool ok = append_text(line, &open_rc, &close_rc, &bytes);
        (void)open_rc; (void)close_rc; (void)bytes;
        return ok;
    }

    void* heartbeat_thread(void*) {
        uint32_t tick = 0;
        uint32_t log_ok = 0;
        uint32_t log_fail = 0;
        (void)append_text("thread: entered; sample interval=2s; max_samples=120\n");

        while (__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE) == 0 &&
               tick < kMaxSamples) {
            const int32_t sleep_rc = sceKernelUsleep(kIntervalUs);
            if (__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE) != 0) break;
            ++tick;
            if (log_sample(tick, sleep_rc, log_ok, log_fail)) ++log_ok;
            else ++log_fail;
            if ((tick % 5) == 0) {
                char summary[128];
                size_t used = 0;
                summary[0] = '\0';
                add_text(summary, sizeof(summary), used, "summary: samples=");
                add_u32(summary, sizeof(summary), used, tick);
                add_text(summary, sizeof(summary), used, " log_ok=");
                add_u32(summary, sizeof(summary), used, log_ok);
                add_text(summary, sizeof(summary), used, " log_fail=");
                add_u32(summary, sizeof(summary), used, log_fail);
                add_text(summary, sizeof(summary), used, "\n");
                (void)append_text(summary);
            }
        }

        char endline[96];
        size_t used = 0;
        endline[0] = '\0';
        add_text(endline, sizeof(endline), used, "thread: exit tick_count=");
        add_u32(endline, sizeof(endline), used, tick);
        add_text(endline, sizeof(endline), used, " checkpoint_ok=");
        add_u32(endline, sizeof(endline), used, log_ok);
        add_text(endline, sizeof(endline), used, " checkpoint_fail=");
        add_u32(endline, sizeof(endline), used, log_fail);
        add_text(endline, sizeof(endline), used, "\n");
        (void)append_text(endline);
        return nullptr;
    }

    bool start_logger() {
        __atomic_store_n(&g_stop, 0, __ATOMIC_RELEASE);
        const int32_t rc = scePthreadCreate(&g_thread, nullptr, heartbeat_thread,
                                            nullptr, "prx_diag_logger");
        char line[80];
        size_t used = 0;
        line[0] = '\0';
        add_text(line, sizeof(line), used, "thread: create_rc=");
        add_i32(line, sizeof(line), used, rc);
        add_text(line, sizeof(line), used, "\n");
        (void)append_text(line);
        if (rc != 0) {
            (void)send_notification("diagnostic: logger thread creation failed");
            return false;
        }
        g_thread_started = 1;
        (void)send_notification("diagnostic: detailed 2-second logger started");
        return true;
    }

    void stop_logger() {
        if (!g_thread_started) return;
        __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE);
        (void)scePthreadJoin(g_thread, nullptr);
        g_thread_started = 0;
        (void)append_text("lifecycle: logger thread joined\n");
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_diag";
    attr_public const char* g_pluginDesc = "Bounded runtime API diagnostics";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000107;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argv;
        (void)send_notification("imgui_prx_diag: plugin_load reached");
        if (!startup_log(argc)) return 0;
        (void)start_logger();
        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc; (void)argv;
        (void)append_text("lifecycle: plugin_unload entered\n");
        stop_logger();
        return 0;
    }

    attr_module_hidden int module_start(size_t args, const void* argp) {
        (void)args; (void)argp;
        return 0;
    }

    attr_module_hidden int module_stop(size_t args, const void* argp) {
        (void)args; (void)argp;
        (void)append_text("lifecycle: module_stop entered\n");
        stop_logger();
        return 0;
    }
}
