#include "frame_hook.h"

#include "Common.h"

#include <stdint.h>

extern "C" void PRX_MenuFrame(uint32_t display_buffer_index);

extern "C" int32_t sceGnmSubmitAndFlipCommandBuffers(
    uint32_t count,
    void* dcb_gpu_addrs[],
    uint32_t* dcb_sizes_in_bytes,
    void* ccb_gpu_addrs[],
    uint32_t* ccb_sizes_in_bytes,
    uint32_t video_out_handle,
    uint32_t display_buffer_index,
    uint32_t flip_mode,
    int64_t flip_arg
);

HOOK_INIT(sceGnmSubmitAndFlipCommandBuffers);

namespace {
    volatile int g_hook_installed = 0;
}

extern "C" int32_t sceGnmSubmitAndFlipCommandBuffers_hook(
    uint32_t count,
    void* dcb_gpu_addrs[],
    uint32_t* dcb_sizes_in_bytes,
    void* ccb_gpu_addrs[],
    uint32_t* ccb_sizes_in_bytes,
    uint32_t video_out_handle,
    uint32_t display_buffer_index,
    uint32_t flip_mode,
    int64_t flip_arg
) {
    if (__atomic_load_n(&g_hook_installed, __ATOMIC_ACQUIRE) != 0) {
        // Runs on the game's existing submit/flip path. This updates input
        // and ImGui draw data without changing the game's command buffers.
        PRX_MenuFrame(display_buffer_index);
    }

    return HOOK_CONTINUE(
        sceGnmSubmitAndFlipCommandBuffers,
        int32_t(*)(uint32_t, void**, uint32_t*, void**, uint32_t*,
                   uint32_t, uint32_t, uint32_t, int64_t),
        count, dcb_gpu_addrs, dcb_sizes_in_bytes,
        ccb_gpu_addrs, ccb_sizes_in_bytes,
        video_out_handle, display_buffer_index, flip_mode, flip_arg
    );
}

extern "C" bool PRX_FrameHookInstall(void) {
    if (__atomic_load_n(&g_hook_installed, __ATOMIC_ACQUIRE) != 0) {
        return true;
    }

    Detour_Construct(&Detour_sceGnmSubmitAndFlipCommandBuffers, DetourMode_x64);
    void* trampoline = Detour_DetourFunction(
        &Detour_sceGnmSubmitAndFlipCommandBuffers,
        reinterpret_cast<uint64_t>(sceGnmSubmitAndFlipCommandBuffers),
        reinterpret_cast<void*>(sceGnmSubmitAndFlipCommandBuffers_hook)
    );

    if (trampoline == nullptr) {
        Detour_Destroy(&Detour_sceGnmSubmitAndFlipCommandBuffers);
        return false;
    }

    __atomic_store_n(&g_hook_installed, 1, __ATOMIC_RELEASE);
    return true;
}

extern "C" void PRX_FrameHookRemove(void) {
    if (__atomic_exchange_n(&g_hook_installed, 0, __ATOMIC_ACQ_REL) == 0) {
        return;
    }

    Detour_Destroy(&Detour_sceGnmSubmitAndFlipCommandBuffers);
}

extern "C" bool PRX_FrameHookIsInstalled(void) {
    return __atomic_load_n(&g_hook_installed, __ATOMIC_ACQUIRE) != 0;
}
