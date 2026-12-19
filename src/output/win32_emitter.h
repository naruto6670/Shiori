#pragma once

#include "core/types.h"
#include <cstdint>
#include <set>
#include <vector>

namespace galpad {

class Win32Emitter {
public:
    Win32Emitter() = default;
    ~Win32Emitter();

    void Execute(const OutputCommand& cmd);
    void ExecuteBatch(const std::vector<OutputCommand>& cmds);
    void ReleaseAll();

private:
    void SendKey(uint16_t vk, bool down);
    void SendMouseButton(BindingKind btn, bool down);
    void SendMouseMove(int dx, int dy);
    void SendMouseWheel(int delta);
    void SendScreenshotSilent();
    void SendScreenshotSnip();

    std::set<uint16_t> pressed_keys_;
    std::set<BindingKind> pressed_mouse_buttons_;
};

} // namespace galpad
