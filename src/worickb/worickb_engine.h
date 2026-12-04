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
    SuiteConfig config{};

    bool menuOpen = false;
    bool shaderEnabled = true;
    int activeTab = 0;

    static Engine& Instance() noexcept {
        static Engine inst;
        return inst;
    }

    void AttachWindow(HWND hwnd) noexcept { windowBridge.Attach(hwnd); }
    void DetachWindow() noexcept { windowBridge.Detach(); }

    void InitModules(std::string_view apiLabel = "Cheri-Lady") {
        config.Load();
        shaderEnabled = config.shaderEnabled;
        shaderParams = config.shader;
        ui.ApplyTheme(static_cast<ShawarmaUI::Theme>(config.theme));
        limiter.ApplyConfig(config);
        monitor.ApplyConfig(config);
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

        limiter.UpdateHotkey(ui, config);
        monitor.UpdateHotkey(ui, config);
        monitor.DrawOSD(ui);

        if (menuOpen) {
            UIRenderer::DrawMainMenu(
                ui, shaderParams, limiter, monitor,
                shaderEnabled, activeTab, config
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
