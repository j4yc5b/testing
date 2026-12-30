#include "imgui.h"
#include <orbis/libkernel.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define attr_public __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak, visibility("hidden")))

namespace {
    static const char kDirectory[] = "/data/GoldHEN/tmp";
    static const char kPath[] = "/data/GoldHEN/tmp/imgui_prx_diagnostics.txt";
    static const int32_t kCreateWrite = 0x200 | 0x001 | 0x400;
    static const int32_t kAppend = 0x200 | 0x001 | 0x008;

    OrbisPthread g_thread;
    volatile int g_stop = 0;
    int g_thread_started = 0;
    int g_context_created = 0;

    void notify(const char* message) {
        OrbisNotificationRequest request = {};
        request.type = NotificationRequest;
        request.unk3 = 0;
        request.useIconImageUri = 1;
        request.targetId = -1;
        strncpy(request.message, message, sizeof(request.message) - 1);
        strncpy(request.iconUri, "cxml://psnotification/tex_icon_system",
                sizeof(request.iconUri) - 1);
        (void)sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
    }

    bool write_line(const char* line, bool truncate_file) {
        (void)sceKernelMkdir(kDirectory, 0777);
        const int32_t flags = truncate_file ? kCreateWrite : kAppend;
        const int32_t fd = sceKernelOpen(kPath, flags, 0777);
        if (fd < 0) return false;
        const size_t length = strlen(line);
        const size_t written = sceKernelWrite(fd, line, length);
        const int32_t close_result = sceKernelClose(fd);
        return written == length && close_result >= 0;
    }

    void* heartbeat(void*) {
        uint32_t count = 0;
        while (__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE) == 0) {
            (void)sceKernelUsleep(10000000);
            if (__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE) != 0) break;
            char line[48];
            const char prefix[] = "heartbeat: count=";
            size_t used = sizeof(prefix) - 1;
            memcpy(line, prefix, used);
            char digits[10];
            size_t n = 0;
            uint32_t value = ++count;
            do {
                digits[n++] = static_cast<char>('0' + (value % 10));
                value /= 10;
            } while (value && n < sizeof(digits));
            while (n) line[used++] = digits[--n];
            line[used++] = '\n';
            line[used] = '\0';
            (void)write_line(line, false);
        }
        return nullptr;
    }

    void start_heartbeat() {
        __atomic_store_n(&g_stop, 0, __ATOMIC_RELEASE);
        if (scePthreadCreate(&g_thread, nullptr, heartbeat, nullptr,
                             "imgui_context_hb") == 0) {
            g_thread_started = 1;
            (void)write_line("heartbeat: started (10-second interval)\n", false);
        } else {
            (void)write_line("heartbeat: thread creation failed\n", false);
        }
    }

    void stop_heartbeat() {
        if (!g_thread_started) return;
        __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE);
        (void)scePthreadJoin(g_thread, nullptr);
        g_thread_started = 0;
    }

    bool initialize_imgui_context() {
        (void)write_line("imgui: context creation begin\n", false);
        if (ImGui::GetCurrentContext() == nullptr) {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
        }
        ImGuiContext* context = ImGui::GetCurrentContext();
        if (context == nullptr) {
            (void)write_line("imgui: context creation FAILED\n", false);
            return false;
        }

        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1920.0f, 1080.0f);
        io.DeltaTime = 1.0f / 60.0f;
        ImGui::StyleColorsDark();

        g_context_created = 1;
        (void)write_line("imgui: context creation SUCCESS\n", false);
        notify("imgui_prx: ImGui context created successfully");
        return true;
    }

    void shutdown_imgui_context() {
        if (ImGui::GetCurrentContext() != nullptr) {
            ImGui::DestroyContext();
        }
        g_context_created = 0;
    }
}

extern "C" {
    attr_public const char* g_pluginName = "imgui_prx_context";
    attr_public const char* g_pluginDesc = "Isolated Dear ImGui context initialization test";
    attr_public const char* g_pluginAuth = "project";
    attr_public uint32_t g_pluginVersion = 0x00000105;

    attr_public int32_t plugin_load(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        notify("imgui_prx: context test plugin_load reached");
        if (!write_line("imgui_prx_context: plugin_load reached\n", true)) {
            notify("imgui_prx: diagnostic file creation failed");
            return -1;
        }

        start_heartbeat();
        if (!initialize_imgui_context()) {
            stop_heartbeat();
            notify("imgui_prx: ImGui context initialization failed");
            return -1;
        }
        return 0;
    }

    attr_public int32_t plugin_unload(int32_t argc, const char* argv[]) {
        (void)argc;
        (void)argv;
        stop_heartbeat();
        shutdown_imgui_context();
        (void)write_line("lifecycle: plugin_unload reached\n", false);
        return 0;
    }

    attr_module_hidden int module_start(size_t args, const void* argp) {
        (void)args; (void)argp; return 0;
    }

    attr_module_hidden int module_stop(size_t args, const void* argp) {
        (void)args; (void)argp;
        stop_heartbeat();
        shutdown_imgui_context();
        return 0;
    }
}
