#include "renderer_discovery.h"

#include <orbis/libkernel.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

namespace {

static const char* kReportPaths[] = {
    "/data/GoldHEN/tmp/renderer_discovery.txt",
    "/data/renderer_discovery.txt",
    "/data/GoldHEN/renderer_discovery.txt"
};
static pthread_t g_worker;
static volatile int g_worker_running = 0;
static bool g_worker_started = false;
static unsigned long g_snapshot_number = 0;
static bool g_controller_connected = false;
static char g_active_report_path[160] = {};
static uint32_t g_previous_inventory_hash = 0;
static size_t g_previous_module_count = 0;
static bool g_have_previous_inventory = false;

static int OpenReport() {
    (void)sceKernelMkdir("/data/GoldHEN", 0777);
    (void)sceKernelMkdir("/data/GoldHEN/tmp", 0777);
    for (size_t i = 0; i < sizeof(kReportPaths) / sizeof(kReportPaths[0]); ++i) {
        const int fd = sceKernelOpen(kReportPaths[i], O_WRONLY | O_CREAT | O_APPEND, 0777);
        if (fd >= 0) {
            snprintf(g_active_report_path, sizeof(g_active_report_path), "%s", kReportPaths[i]);
            return fd;
        }
    }
    return -1;
}
static const size_t kMaxModules = 128;

static void WriteText(int fd, const char* text) {
    if (fd < 0 || text == nullptr) return;
    const size_t length = strlen(text);
    if (length != 0) {
        // A short write is possible; continue until the line is complete.
        size_t written = 0;
        while (written < length) {
            const size_t amount = sceKernelWrite(fd, text + written, length - written);
            if (amount == 0 || amount == static_cast<size_t>(-1)) break;
            written += amount;
        }
    }
}

static void WriteFormat(int fd, const char* format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    WriteText(fd, line);
}

static bool HasText(const char* value, const char* needle) {
    return value != nullptr && needle != nullptr && strstr(value, needle) != nullptr;
}

static void WriteProtection(int fd, uint32_t index, uint32_t size, int32_t prot) {
    char flags[4] = {'-', '-', '-', '\0'};
    if (prot & ORBIS_KERNEL_PROT_CPU_READ) flags[0] = 'R';
    if (prot & ORBIS_KERNEL_PROT_CPU_WRITE) flags[1] = 'W';
    if (prot & ORBIS_KERNEL_PROT_CPU_EXEC) flags[2] = 'X';

    WriteFormat(fd, "    SEGMENT %u: size=%u bytes cpu=%s gpu=0x%X\n",
                index, size, flags,
                static_cast<unsigned>(prot) & (ORBIS_KERNEL_PROT_GPU_READ | ORBIS_KERNEL_PROT_GPU_WRITE));
}

static void CheckSymbol(int fd, OrbisKernelModule module, const char* symbol) {
    void* address = nullptr;
    const int32_t result = sceKernelDlsym(static_cast<int32_t>(module), symbol, &address);
    WriteFormat(fd, "    SYMBOL %-38s %s\n", symbol,
                (result == 0 && address != nullptr) ? "FOUND" : "NOT_FOUND_OR_NOT_EXPORTED");
}

static void InspectGraphicsSymbols(int fd, OrbisKernelModule module, const char* name) {
    if (HasText(name, "Gnm") || HasText(name, "GNM")) {
        WriteFormat(fd, "  GRAPHICS EXPORT CHECKS (%s):\n", name);
        CheckSymbol(fd, module, "sceGnmSubmitCommandBuffers");
        CheckSymbol(fd, module, "sceGnmSubmitAndFlipCommandBuffers");
    }
    if (HasText(name, "VideoOut")) {
        WriteFormat(fd, "  VIDEO-OUT EXPORT CHECKS (%s):\n", name);
        CheckSymbol(fd, module, "sceVideoOutSubmitFlip");
        CheckSymbol(fd, module, "sceVideoOutRegisterBuffers");
    }
    if (HasText(name, "Pad")) {
        WriteFormat(fd, "  CONTROLLER EXPORT CHECKS (%s):\n", name);
        CheckSymbol(fd, module, "scePadReadState");
        CheckSymbol(fd, module, "scePadRead");
    }
}

} // namespace

namespace RendererDiscovery {

bool Run(bool controllerConnected) {
    const int fd = OpenReport();
    if (fd < 0) return false;
    ++g_snapshot_number;
    const time_t now = time(nullptr);
    WriteText(fd, "\n============================================================\n");
    WriteFormat(fd, "SNAPSHOT: %lu\nTIME_UNIX: %lld\nREPORT_PATH: %s\nUPDATE_INTERVAL_SECONDS: 30\n",
                g_snapshot_number, static_cast<long long>(now), g_active_report_path);

    WriteText(fd,
        "HAVIK - GTA V RENDERER DISCOVERY\n"
        "Mode: PASSIVE INVENTORY ONLY\n"
        "No hooks installed; no command buffers changed; no arbitrary memory read.\n"
        "Addresses are intentionally omitted.\n\n");

 
    // Documented read-only system and process metadata.
    OrbisKernelSwVersion sw = {};
    sw.Size = sizeof(sw);
    const int32_t swResult = sceKernelGetSystemSwVersion(&sw);
    WriteText(fd, "SYSTEM AND PROCESS:\n");
    WriteFormat(fd, "  firmware_query=%s result=%d version_string=%s version=0x%08X\n",
                swResult == 0 ? "OK" : "FAILED", swResult,
                sw.VersionString[0] ? sw.VersionString : "UNKNOWN", sw.Version);
    const pid_t processId = getpid();
    WriteFormat(fd, "  process_id=%d\n", static_cast<int>(processId));
    OrbisAppInfo appInfo = {};
    const int32_t appResult = sceKernelGetAppInfo(processId, &appInfo);
    WriteFormat(fd, "  app_info_query=%s result=%d title_id=%s\n",
                appResult == 0 ? "OK" : "FAILED", appResult,
                appResult == 0 && appInfo.TitleId[0] ? appInfo.TitleId : "UNKNOWN");
    WriteFormat(fd, "  controller_backend=%s\n",
                controllerConnected ? "CONNECTED" : "NOT_CONNECTED_OR_UNAVAILABLE");
    WriteText(fd, "  flexible_memory_query=NOT_QUERIED (OpenOrbis API takes a size value, not an output pointer)\n");
    WriteFormat(fd, "  cpu_frequency_query_hz=%d\n", sceKernelGetCpuFrequency());

    OrbisKernelModule modules[kMaxModules] = {};
    size_t moduleCount = 0;
    const int32_t listResult = sceKernelGetModuleList(
        modules, kMaxModules, &moduleCount);

    WriteFormat(fd, "MODULE ENUMERATION: %s (result=%d, reported_count=%zu, capacity=%zu)\n",
                listResult == 0 ? "OK" : "FAILED",
                listResult, moduleCount, kMaxModules);

    if (listResult != 0) {
        WriteText(fd, "Renderer conclusions: NOT VERIFIED (module list unavailable).\n");
        WriteText(fd, "INVENTORY_STATUS: FAILED; no renderer conclusion can be made.\n");
        sceKernelClose(fd);
        return true;
    }

    if (moduleCount > kMaxModules) moduleCount = kMaxModules;

    unsigned graphicsLike = 0;
    unsigned videoOutLike = 0;
    unsigned padLike = 0;
    uint32_t inventoryHash = 2166136261u;

    WriteText(fd, "\nLOADED MODULES:\n");
    for (size_t i = 0; i < moduleCount; ++i) {
        OrbisKernelModuleInfo info = {};
        info.size = sizeof(info);

        const int32_t infoResult = sceKernelGetModuleInfo(modules[i], &info);
        if (infoResult != 0) {
            WriteFormat(fd, "  MODULE[%zu] handle=%u INFO_FAILED result=%d\n",
                        i, modules[i], infoResult);
            continue;
        }

        info.name[sizeof(info.name) - 1] = '\0';
        const char* name = info.name[0] ? info.name : "(unnamed)";
        inventoryHash = (inventoryHash ^ static_cast<uint32_t>(modules[i])) * 16777619u;
        for (const char* ch = name; *ch; ++ch)
            inventoryHash = (inventoryHash ^ static_cast<uint8_t>(*ch)) * 16777619u;
        const bool isGnm = HasText(name, "Gnm") || HasText(name, "GNM");
        const bool isVideo = HasText(name, "VideoOut");
        const bool isPad = HasText(name, "Pad");

        if (isGnm) ++graphicsLike;
        if (isVideo) ++videoOutLike;
        if (isPad) ++padLike;

        WriteFormat(fd, "  MODULE[%zu] handle=%u name=%s segments=%u\n",
                    i, modules[i], name, info.segmentCount);

        uint32_t segmentCount = info.segmentCount;
        if (segmentCount > 4) segmentCount = 4;
        for (uint32_t s = 0; s < segmentCount; ++s) {
            WriteProtection(fd, s, info.segmentInfo[s].size,
                            info.segmentInfo[s].prot);
        }

        InspectGraphicsSymbols(fd, modules[i], name);
    }

    WriteText(fd, "\nSUMMARY:\n");
    WriteFormat(fd, "  modules_enumerated=%zu\n", moduleCount);
    WriteFormat(fd, "  GNM_named_modules=%u\n", graphicsLike);
    WriteFormat(fd, "  VideoOut_named_modules=%u\n", videoOutLike);
    WriteFormat(fd, "  Pad_named_modules=%u\n", padLike);
    const char* inventoryChange = !g_have_previous_inventory ? "BASELINE" :
        ((inventoryHash != g_previous_inventory_hash || moduleCount != g_previous_module_count)
            ? "CHANGED" : "UNCHANGED");
    WriteFormat(fd, "  inventory_change=%s previous_module_count=%zu current_hash=0x%08X previous_hash=0x%08X\n",
                inventoryChange, g_previous_module_count, inventoryHash, g_previous_inventory_hash);
    g_previous_inventory_hash = inventoryHash;
    g_previous_module_count = moduleCount;
    g_have_previous_inventory = true;
    WriteText(fd, "  GTA_V_RENDER_CALLBACK=NOT_VERIFIED\n");
    WriteText(fd, "  SAFE_NEXT_STEP=REVIEW_MODULE_AND_EXPORT_RESULTS\n");
    WriteText(fd, "\nNOTE: A loaded library or exported symbol does not prove GTA V calls it for frame presentation.\n");

    WriteText(fd, "\nSTATUS: snapshot complete; next refresh in approximately 30 seconds.\n");
    sceKernelClose(fd);
    return true;
}

static void* DiscoveryWorker(void*) {
    // Give the game/plugin loader time to settle before the first inventory call.
    for (int second = 0; second < 10; ++second) {
        if (!__atomic_load_n(&g_worker_running, __ATOMIC_ACQUIRE)) return nullptr;
        sleep(1);
    }
    if (__atomic_load_n(&g_worker_running, __ATOMIC_ACQUIRE)) {
        (void)Run(g_controller_connected);
    }
    while (__atomic_load_n(&g_worker_running, __ATOMIC_ACQUIRE)) {
        for (int second = 0; second < 30; ++second) {
            if (!__atomic_load_n(&g_worker_running, __ATOMIC_ACQUIRE)) break;
            sleep(1);
        }
        if (__atomic_load_n(&g_worker_running, __ATOMIC_ACQUIRE)) {
            (void)Run(g_controller_connected);
        }
    }
    return nullptr;
}

bool Start(bool controllerConnected) {
    if (g_worker_started) return true;
    g_controller_connected = controllerConnected;
    g_snapshot_number = 0;
    g_have_previous_inventory = false;
    const int sessionFd = OpenReport();
    if (sessionFd < 0) return false;
    WriteText(sessionFd, "\n############################################################\n");
    WriteFormat(sessionFd, "SESSION_START time=%lld pid=%d interval_seconds=30\n",
                static_cast<long long>(time(nullptr)), static_cast<int>(getpid()));
    WriteText(sessionFd, "WORKER_STARTING: first inventory delayed 10 seconds; ImGui/controller initialization disabled.\\n");
    sceKernelClose(sessionFd);
    __atomic_store_n(&g_worker_running, 1, __ATOMIC_RELEASE);
    const int result = pthread_create(&g_worker, nullptr, DiscoveryWorker, nullptr);
    if (result != 0) {
        __atomic_store_n(&g_worker_running, 0, __ATOMIC_RELEASE);
        return false;
    }
    g_worker_started = true;
    return true;
}

void Stop() {
    if (!g_worker_started) return;
    __atomic_store_n(&g_worker_running, 0, __ATOMIC_RELEASE);
    pthread_join(g_worker, nullptr);
    g_worker_started = false;
}

} // namespace RendererDiscovery
