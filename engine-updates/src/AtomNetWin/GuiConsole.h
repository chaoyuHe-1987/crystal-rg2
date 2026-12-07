#pragma once
#include <windows.h>
#include <string>

namespace guiConsole {
// WM_COMMAND notification posted when a complete line is ready for the GUI thread.
constexpr unsigned lineReady = 910;
bool start(HWND owner);
bool takeLine(std::wstring &line);
void shutdown();
}
