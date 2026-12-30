#include "imgui.h"
#include "imgui_impl_orbis_pad.h"
#include "renderer_discovery.h"

#include <orbis/libkernel.h>
#include <stddef.h>

namespace {
bool g_initialized = false;

void InitializePlugin() {
    if (ImGui::GetCurrentContext() == nullptr) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
    }
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;
    ImGui::StyleColorsDark();
    ImGui_ImplOrbisPad::Init(1, 0);
    g_initialized = true;
}
}

extern "C" __attribute__((weak, visibility("hidden")))
int module_start(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    return 0;
}

extern "C" int module_stop(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    RendererDiscovery::Stop();
    if (g_initialized) {
        ImGui_ImplOrbisPad::Shutdown();
        if (ImGui::GetCurrentContext() != nullptr) ImGui::DestroyContext();
        g_initialized = false;
    }
    return 0;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_load(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    InitializePlugin();
    const bool started = RendererDiscovery::Start(ImGui_ImplOrbisPad::IsConnected());
    return started ? 0 : -1;
}

extern "C" __attribute__((visibility("default")))
int32_t plugin_unload(int32_t argc, const char* argv[]) {
    (void)argc;
    (void)argv;
    RendererDiscovery::Stop();
    if (g_initialized) {
        ImGui_ImplOrbisPad::Shutdown();
        if (ImGui::GetCurrentContext() != nullptr) ImGui::DestroyContext();
        g_initialized = false;
    }
    return 0;
}
