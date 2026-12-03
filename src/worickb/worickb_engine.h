#pragma once

#include <string_view>

#include "worickb_window_bridge.h"
#include "worickb_ui_tabs.h"

namespace WorickB {

class Engine {
public:
    WorickBShaderParams shaderParams{};
    ShawarmaUI::Context ui{};
    FPSLimiter limiter{};
    PerformanceMonitor monitor{};

    bool menuOpen = false;
    bool shaderEnabled = true;
    int activeTab = 0;
    int sharedLang = 1; // 0 = EN, 1 = PT-BR

    static Engine& Instance() noexcept {
        static Engine inst;
        return inst;
    }

    void AttachWindow(HWND hwnd) noexcept {
        windowBridge.Attach(hwnd);
    }

    void DetachWindow() noexcept {
        windowBridge.Detach();
    }

    void InitModules(std::string_view apiLabel = "DXVK-Sarek") {
        limiter.Init();
        monitor.Init(apiLabel);
    }

    void ShutdownModules() {
        DetachWindow();
        limiter.Shutdown();
        monitor.Shutdown();
    }

    void BuildUIFrame(int width, int height) {
        ui.BeginHUDFrame(width, height);
        windowBridge.PollInput(ui);

        if (ui.IsKeyPressed(KeyHome) || ui.IsKeyPressed(KeyInsert)) {
            menuOpen = !menuOpen;
        }

        windowBridge.SyncCursorState(menuOpen);

        limiter.UpdateHotkey(ui);
        monitor.UpdateHotkey(ui);
        monitor.DrawOSD(ui);

        if (menuOpen) {
            UIRenderer::DrawMainMenu(
                ui, shaderParams, limiter, monitor,
                shaderEnabled, activeTab, sharedLang
            );
            ui.DrawSoftwareCursor();
        }
    }

private:
    static constexpr unsigned int KeyHome = 0x24;
    static constexpr unsigned int KeyInsert = 0x2D;
    WindowBridge windowBridge{};
};

} // namespace WorickB
