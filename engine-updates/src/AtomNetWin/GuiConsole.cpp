#include "GuiConsole.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <process.h>
#include <utility>

// Keep cooked console editing on a reader thread. Only the GUI thread runs
// RG2 commands, so both input paths operate on the displayed net.
namespace {
HANDLE input = INVALID_HANDLE_VALUE;
HANDLE reader = nullptr;
DWORD originalMode = 0;
HWND ownerWindow = nullptr;
std::atomic<bool> stopping{false};
std::mutex linesMutex;
std::deque<std::wstring> lines;

unsigned __stdcall readLines(void *) {
    wchar_t buffer[1024];
    std::wstring line;
    while (!stopping.load()) {
        DWORD count = 0;
        if (!ReadConsoleW(input, buffer, 1024, &count, nullptr) || count == 0) break;
        for (DWORD i = 0; i < count && !stopping.load(); ++i) {
            if (buffer[i] == L'\r') continue;
            if (buffer[i] != L'\n') {
                line.push_back(buffer[i]);
                continue;
            }
            {
                std::lock_guard<std::mutex> lock(linesMutex);
                lines.emplace_back(std::move(line));
            }
            line.clear();
            if (!PostMessageW(ownerWindow, WM_COMMAND, guiConsole::lineReady, 0)) return 0;
        }
    }
    return 0;
}
}

bool guiConsole::start(HWND owner) {
    input = GetStdHandle(STD_INPUT_HANDLE);
    if (!GetConsoleMode(input, &originalMode)) return false;
    if (!SetConsoleMode(input, originalMode | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT))
        return false;
    stopping = false;
    ownerWindow = owner;
    reader = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, readLines, nullptr, 0, nullptr));
    if (!reader) SetConsoleMode(input, originalMode);
    return reader != nullptr;
}

bool guiConsole::takeLine(std::wstring &line) {
    std::lock_guard<std::mutex> lock(linesMutex);
    if (lines.empty()) return false;
    line = std::move(lines.front());
    lines.pop_front();
    return true;
}

void guiConsole::shutdown() {
    if (!reader) return;
    stopping = true;
    // A read can start between checking the flag and requesting cancellation.
    do {
        CancelSynchronousIo(reader);
    } while (WaitForSingleObject(reader, 25) == WAIT_TIMEOUT);
    CloseHandle(reader);
    reader = nullptr;
    SetConsoleMode(input, originalMode);
    lines.clear();
}
