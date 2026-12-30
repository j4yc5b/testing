#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Installs/removes a GoldHEN detour on the game's GNM submit-and-flip call.
// The callback advances the existing ImGui/controller frame only; it does
// not yet append an overlay command buffer to the game's GPU submission.
bool PRX_FrameHookInstall(void);
void PRX_FrameHookRemove(void);
bool PRX_FrameHookIsInstalled(void);

#ifdef __cplusplus
}
#endif
