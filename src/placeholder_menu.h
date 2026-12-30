#pragma once

#include "imgui_impl_orbis_pad.h"

namespace PlaceholderMenu {
    void Draw(const ImGui_ImplOrbisPad::InputState& input);
    bool IsOpen();
}
