#include "renderer_discovery.h"

#include <stddef.h>
#include <stdint.h>

extern "C" __attribute__((weak, visibility("hidden")))
int module_start(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    return RendererDiscovery::Start(false) ? 0 : -1;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    RendererDiscovery::Stop();
    return 0;
}
