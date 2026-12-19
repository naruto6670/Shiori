#include "output/win32_emitter.h"

#include <windows.h>
#include <vector>

namespace galpad {
namespace {

bool IsExtendedKey(uint16_t vk) {
    switch (vk) {
    case VK_PRIOR:
    case VK_NEXT:
    case VK_END:
    case VK_HOME:
    case VK_LEFT:
    case VK_UP:
    case VK_RIGHT:
    case VK_DOWN:
    case VK_INSERT:
    case VK_DELETE:
    case VK_LWIN:
    case VK_RWIN:
    case VK_SNAPSHOT:
    case VK_RCONTROL:
    case VK_RMENU:
    case VK_DIVIDE:
        return true;
    default:
        return false;
    }
}

INPUT MakeKeyInput(uint16_t vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    DWORD flags = down ? 0 : KEYEVENTF_KEYUP;
    if (IsExtendedKey(vk)) flags |= KEYEVENTF_EXTENDEDKEY;
    in.ki.dwFlags = flags;
    return in;
}

DWORD MouseFlagsForButton(BindingKind btn, bool down) {
    switch (btn) {
    case BindingKind::MouseLeft: return down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    case BindingKind::MouseRight: return down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    case BindingKind::MouseMiddle: return down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
    default: return 0;
    }
}

} // namespace

Win32Emitter::~Win32Emitter() {
    ReleaseAll();
}

void Win32Emitter::SendKey(uint16_t vk, bool down) {
    if (vk == 0) return;
    INPUT in = MakeKeyInput(vk, down);
    SendInput(1, &in, sizeof(INPUT));
    if (down) pressed_keys_.insert(vk);
    else pressed_keys_.erase(vk);
}

void Win32Emitter::SendMouseButton(BindingKind btn, bool down) {
    DWORD flags = MouseFlagsForButton(btn, down);
    if (flags == 0) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = flags;
    SendInput(1, &in, sizeof(INPUT));
    if (down) pressed_mouse_buttons_.insert(btn);
    else pressed_mouse_buttons_.erase(btn);
}

void Win32Emitter::SendMouseMove(int dx, int dy) {
    if (dx == 0 && dy == 0) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}

void Win32Emitter::SendMouseWheel(int delta) {
    if (delta == 0) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.mouseData = static_cast<DWORD>(delta);
    in.mi.dwFlags = MOUSEEVENTF_WHEEL;
    SendInput(1, &in, sizeof(INPUT));
}

void Win32Emitter::SendScreenshotSilent() {
    INPUT seq[4]{};
    seq[0] = MakeKeyInput(VK_LWIN, true);
    seq[1] = MakeKeyInput(VK_SNAPSHOT, true);
    seq[2] = MakeKeyInput(VK_SNAPSHOT, false);
    seq[3] = MakeKeyInput(VK_LWIN, false);
    SendInput(4, seq, sizeof(INPUT));
}

void Win32Emitter::SendScreenshotSnip() {
    INPUT seq[6]{};
    seq[0] = MakeKeyInput(VK_LWIN, true);
    seq[1] = MakeKeyInput(VK_LSHIFT, true);
    seq[2] = MakeKeyInput('S', true);
    seq[3] = MakeKeyInput('S', false);
    seq[4] = MakeKeyInput(VK_LSHIFT, false);
    seq[5] = MakeKeyInput(VK_LWIN, false);
    SendInput(6, seq, sizeof(INPUT));
}

void Win32Emitter::ReleaseAll() {
    std::vector<INPUT> seq;
    for (auto it = pressed_mouse_buttons_.rbegin(); it != pressed_mouse_buttons_.rend(); ++it) {
        DWORD flags = MouseFlagsForButton(*it, false);
        if (flags != 0) {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dwFlags = flags;
            seq.push_back(in);
        }
    }
    pressed_mouse_buttons_.clear();

    for (auto it = pressed_keys_.rbegin(); it != pressed_keys_.rend(); ++it) {
        seq.push_back(MakeKeyInput(*it, false));
    }
    pressed_keys_.clear();

    if (!seq.empty()) {
        SendInput(static_cast<UINT>(seq.size()), seq.data(), sizeof(INPUT));
    }
}

void Win32Emitter::Execute(const OutputCommand& cmd) {
    switch (cmd.type) {
    case OutputCommandType::KeyDown:
        SendKey(cmd.vk, true);
        break;
    case OutputCommandType::KeyUp:
        SendKey(cmd.vk, false);
        break;
    case OutputCommandType::KeyTap: {
        INPUT seq[2]{MakeKeyInput(cmd.vk, true), MakeKeyInput(cmd.vk, false)};
        SendInput(2, seq, sizeof(INPUT));
        break;
    }
    case OutputCommandType::MouseMove:
        SendMouseMove(cmd.dx, cmd.dy);
        break;
    case OutputCommandType::MouseDown:
        SendMouseButton(cmd.mouse_button, true);
        break;
    case OutputCommandType::MouseUp:
        SendMouseButton(cmd.mouse_button, false);
        break;
    case OutputCommandType::MouseClick: {
        INPUT seq[2]{};
        seq[0].type = INPUT_MOUSE;
        seq[0].mi.dwFlags = MouseFlagsForButton(cmd.mouse_button, true);
        seq[1].type = INPUT_MOUSE;
        seq[1].mi.dwFlags = MouseFlagsForButton(cmd.mouse_button, false);
        if (seq[0].mi.dwFlags != 0) SendInput(2, seq, sizeof(INPUT));
        break;
    }
    case OutputCommandType::MouseWheel:
        SendMouseWheel(cmd.wheel_delta);
        break;
    case OutputCommandType::ScreenshotSilent:
        SendScreenshotSilent();
        break;
    case OutputCommandType::ScreenshotSnip:
        SendScreenshotSnip();
        break;
    case OutputCommandType::ScreenshotMonitor:
    case OutputCommandType::ScreenshotWindow:
        // Handled by AppController using WIC single-screen/window PNG capture
        break;
    case OutputCommandType::ReleaseAll:
        ReleaseAll();
        break;
    }
}

void Win32Emitter::ExecuteBatch(const std::vector<OutputCommand>& cmds) {
    for (const auto& cmd : cmds) Execute(cmd);
}

} // namespace galpad
