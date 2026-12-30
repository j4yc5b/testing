#pragma once

// Passive runtime inventory only. This does not install hooks, read arbitrary
// process memory, or modify graphics state.
namespace RendererDiscovery {
    void Run(bool controllerConnected);\n    bool Start(bool controllerConnected);\n    void Stop();
}
