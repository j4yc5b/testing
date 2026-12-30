#pragma once

// Passive runtime inventory only. This does not install hooks, read arbitrary
// process memory, or modify graphics state.
namespace RendererDiscovery {
    bool Run(bool controllerConnected);
    bool Start(bool controllerConnected);
    void Stop();
}
