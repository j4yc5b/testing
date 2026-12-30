#include "renderer_discovery.h"

#include <orbis/libkernel.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>

namespace {

static const char* kReportPath = "/data/GoldHEN/tmp/renderer_discovery.txt";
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

void Run(bool controllerConnected) {
    const int fd = sceKernelOpen(kReportPath, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0) return;

    WriteText(fd,
        "HAVIK - GTA V RENDERER DISCOVERY\n"
        "Mode: PASSIVE INVENTORY ONLY\n"
        "No hooks installed; no command buffers changed; no arbitrary memory read.\n"
        "Addresses are intentionally omitted.\n\n");

 
    // Documented read-only system and process metadata.
    OrbisKernelSwVersion sw = {};
    sw.Size = sizeof(sw);
    const int32_t swResult = sceKernelGetSystemSwVersion(&sw);
    WriteText(fd, "SYSTEM AND PROCESS:\\n");
    WriteFormat(fd, "  firmware_query=%s result=%d version_string=%s version=0x%08X\\n",
                swResult == 0 ? "OK" : "FAILED", swResult,
                sw.VersionString[0] ? sw.VersionString : "UNKNOWN", sw.Version);
    const pid_t processId = getpid();
    WriteFormat(fd, "  process_id=%d\\n", static_cast<int>(processId));
    OrbisAppInfo appInfo = {};
    const int32_t appResult = sceKernelGetAppInfo(processId, &appInfo);
    WriteFormat(fd, "  app_info_query=%s result=%d title_id=%s\\n",
                appResult == 0 ? "OK" : "FAILED", appResult,
                appResult == 0 && appInfo.TitleId[0] ? appInfo.TitleId : "UNKNOWN");
    WriteFormat(fd, "  controller_backend=%s\\n",
                controllerConnected ? "CONNECTED" : "NOT_CONNECTED_OR_UNAVAILABLE");
    size_t flexibleMemory = 0;
    const int32_t memoryResult = sceKernelAvailableFlexibleMemorySize(&flexibleMemory);
    WriteFormat(fd, "  flexible_memory_query=%s result=%d available_bytes=%zu\\n",
                memoryResult == 0 ? "OK" : "FAILED", memoryResult, flexibleMemory);
    WriteFormat(fd, "  cpu_frequency_query_hz=%d\\n", sceKernelGetCpuFrequency());

    OrbisKernelModule modules[kMaxModules] = {};
    size_t moduleCount = 0;
    const int32_t listResult = sceKernelGetModuleList(
        modules, kMaxModules, &moduleCount);

    WriteFormat(fd, "MODULE ENUMERATION: %s (result=%d, reported_count=%zu, capacity=%zu)\n",
                listResult == 0 ? "OK" : "FAILED",
                listResult, moduleCount, kMaxModules);

    if (listResult != 0) {
        WriteText(fd, "Renderer conclusions: NOT VERIFIED (module list unavailable).\n");
        sceKernelClose(fd);
        return;
    }

    if (moduleCount > kMaxModules) moduleCount = kMaxModules;

    unsigned graphicsLike = 0;
    unsigned videoOutLike = 0;
    unsigned padLike = 0;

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
    WriteText(fd, "  GTA_V_RENDER_CALLBACK=NOT_VERIFIED\n");
    WriteText(fd, "  SAFE_NEXT_STEP=REVIEW_MODULE_AND_EXPORT_RESULTS\n");
    WriteText(fd, "\nNOTE: A loaded library or exported symbol does not prove GTA V calls it for frame presentation.\n");

    sceKernelClose(fd);
}

} // namespace RendererDiscovery
