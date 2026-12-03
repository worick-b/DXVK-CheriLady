#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace WorickB {

class WindowBridge {
public:
    void Attach(HWND hwnd) noexcept {
        if (hwnd == nullptr || hwnd == targetHwnd || !IsWindow(hwnd)) return;
        RECT rc{};
        if (!GetClientRect(hwnd, &rc)) return;
        if ((rc.right - rc.left) <= 400 || (rc.bottom - rc.top) <= 300) return;
        targetHwnd = hwnd;
    }

    void Detach() noexcept {
        ReleaseClip();
        targetHwnd = nullptr;
    }

    void SyncCursorState(bool menuOpen) noexcept {
        if (!menuOpen || targetHwnd == nullptr || GetForegroundWindow() != targetHwnd) {
            ReleaseClip();
            return;
        }

        if (!cursorShown) {
            while (ShowCursor(TRUE) < 0) {}
            cursorShown = true;
        }

        RECT rc{};
        if (GetClientRect(targetHwnd, &rc)) {
            POINT tl{ rc.left, rc.top };
            POINT br{ rc.right, rc.bottom };
            ClientToScreen(targetHwnd, &tl);
            ClientToScreen(targetHwnd, &br);
            RECT clipRect{ tl.x, tl.y, br.x, br.y };
            ClipCursor(&clipRect);
        }
    }

    void ReleaseClip() noexcept {
        ClipCursor(nullptr);
        cursorShown = false;
    }

    [[nodiscard]] bool IsWindowFocused() const noexcept {
        return targetHwnd != nullptr && GetForegroundWindow() == targetHwnd;
    }

private:
    HWND targetHwnd = nullptr;
    bool cursorShown = false;
};

} // namespace WorickB
