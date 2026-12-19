#pragma once
#include <windows.h>
#include <string>

namespace galpad {
// delta == 0 toggles mute for the foreground process only.
std::string ChangeGameAudio(DWORD pid, int delta);
}
