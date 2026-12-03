#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <cstddef>

#include "ShawarmaUI_VK.h"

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

    [[nodiscard]] bool IsWindowFocused() const noexcept {
        return targetHwnd != nullptr && GetForegroundWindow() == targetHwnd;
    }

    void PollInput(ShawarmaUI::Context& ui) const noexcept {
        if (!IsWindowFocused()) {
            ui.ClearInputState();
            return;
        }

        POINT pt{};
        GetCursorPos(&pt);
        ScreenToClient(targetHwnd, &pt);

        bool leftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        bool rightDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;

        std::array<bool, 256> keys{};
        constexpr std::array<int, 21> watchedKeys = {
            VK_ESCAPE, VK_PAUSE, VK_PRIOR, VK_NEXT, VK_END, VK_HOME,
            VK_INSERT, VK_DELETE, VK_SNAPSHOT,
            VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6,
            VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12
        };
        for (int vk : watchedKeys) {
            keys.at(static_cast<size_t>(vk)) = (GetAsyncKeyState(vk) & 0x8000) != 0;
        }

        ui.UpdateInputState({ pt.x, pt.y }, leftDown, rightDown, keys);
    }

    void SyncCursorState(bool menuOpen) noexcept {
        if (!menuOpen || !IsWindowFocused()) {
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

private:
    HWND targetHwnd = nullptr;
    bool cursorShown = false;
};

} // namespace WorickB
