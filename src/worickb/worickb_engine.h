#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "worickb_shader_params.h"
#include "ShawarmaUI_VK.h"
#include "worickb_limiter.h"
#include "worickb_monitor.h"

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
        if (hwnd == nullptr || hwnd == targetHwnd || !IsWindow(hwnd)) return;
        RECT rc{};
        if (!GetClientRect(hwnd, &rc)) return;
        if ((rc.right - rc.left) <= 400 || (rc.bottom - rc.top) <= 300) return;

        LONG_PTR curProc = GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
        if (curProc == reinterpret_cast<LONG_PTR>(HookedWndProc)) return;

        DetachWindow();
        targetHwnd = hwnd;
        origWndProc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(HookedWndProc)));
    }

    void DetachWindow() noexcept {
        if (targetHwnd != nullptr && origWndProc != nullptr && IsWindow(targetHwnd)) {
            LONG_PTR curProc = GetWindowLongPtrW(targetHwnd, GWLP_WNDPROC);
            if (curProc == reinterpret_cast<LONG_PTR>(HookedWndProc)) {
                SetWindowLongPtrW(targetHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(origWndProc));
            }
        }
        targetHwnd = nullptr;
        origWndProc = nullptr;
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

        if (ui.IsKeyPressed(VK_HOME) || ui.IsKeyPressed(VK_INSERT)) {
            menuOpen = !menuOpen;
            if (menuOpen) {
                while (ShowCursor(TRUE) < 0) {}
            }
        }

        limiter.UpdateHotkey(ui);
        monitor.UpdateHotkey(ui);
        monitor.DrawOSD(ui);

        if (menuOpen) {
            DrawMainMenu();
            ui.DrawSoftwareCursor();
        }
    }

private:
    HWND targetHwnd = nullptr;
    WNDPROC origWndProc = nullptr;

    static LRESULT CALLBACK HookedWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        auto& eng = Engine::Instance();
        bool captured = eng.ui.HandleExternalMessage(msg, wParam, lParam);
        if (eng.menuOpen) {
            if (msg == WM_SETCURSOR) {
                SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                return TRUE;
            }
            if (captured || (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST)) {
                return 0;
            }
        }
        if (eng.origWndProc != nullptr && eng.origWndProc != HookedWndProc) {
            return CallWindowProcW(eng.origWndProc, hwnd, msg, wParam, lParam);
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void DrawMainMenu() {
        ui.SetCursorPos(24, 24);
        auto mainPanel = ui.Panel("WORICKB SUITE - VULKAN EDITION", {}, 420);

        std::vector<std::string> tabs = { "Shader", "Limitador", "Monitor", "Visual" };
        ui.TabBar(activeTab, tabs, 28);
        ui.Separator();

        if (activeTab == 0) {
            DrawShaderTab();
        } else if (activeTab == 1) {
            limiter.DrawUI(ui, sharedLang);
        } else if (activeTab == 2) {
            monitor.DrawSettingsUI(ui, sharedLang);
        } else if (activeTab == 3) {
            if (ui.Button("Alternar Tema da UI", -1, 30)) ui.CycleTheme();
            ui.Spacing();
            ui.TextColored(ui.style.textDim, "Atalho Menu: HOME ou INSERT");
            ui.TextColored(ui.style.textDim, "Atalho Limitador: DELETE | Monitor: F9");
        }
    }

    void DrawShaderTab() {
        ui.ToggleSwitch("Ativar Pos-Processamento WorickB", shaderEnabled);
        bool dbgMask = (shaderParams.debugSkinMask != 0);
        if (ui.ToggleSwitch("Visualizar Mascara de Pele (Debug)", dbgMask)) {
            shaderParams.debugSkinMask = dbgMask ? 1 : 0;
        }
        ui.Separator();

        std::array<char, 48> buf{};

        std::snprintf(buf.data(), buf.size(), "Neutralizar Tons (Defog): %.2f", shaderParams.defogStrength);
        ui.SliderFloat(shaderParams.defogStrength, 0.0f, 1.0f, -1, 22, buf.data());

        std::snprintf(buf.data(), buf.size(), "Vivacidade Cores: %.2f", shaderParams.colorVibrancy);
        ui.SliderFloat(shaderParams.colorVibrancy, 0.8f, 1.5f, -1, 22, buf.data());

        std::snprintf(buf.data(), buf.size(), "Protecao de Pele: %.2f", shaderParams.skinProtection);
        ui.SliderFloat(shaderParams.skinProtection, 0.0f, 1.0f, -1, 22, buf.data());

        std::snprintf(buf.data(), buf.size(), "Curva Contraste: %.2f  (Int: %.2f)", shaderParams.fCurve, shaderParams.fIntensity);
        ui.SliderFloat(shaderParams.fCurve, 1.0f, 3.0f, -1, 22, buf.data());

        bool aaOn = (shaderParams.enableAA != 0);
        if (ui.ToggleSwitch("Anti-Aliasing (FXAA)", aaOn)) shaderParams.enableAA = aaOn ? 1 : 0;
        if (aaOn) {
            std::snprintf(buf.data(), buf.size(), "Forca FXAA: %.2f", shaderParams.aaStrength);
            ui.SliderFloat(shaderParams.aaStrength, 0.0f, 1.0f, -1, 22, buf.data());
        }

        bool sharpOn = (shaderParams.enableSharp != 0);
        if (ui.ToggleSwitch("Nitidez Adaptativa (CAS)", sharpOn)) shaderParams.enableSharp = sharpOn ? 1 : 0;
        if (sharpOn) {
            std::snprintf(buf.data(), buf.size(), "Forca CAS: %.2f", shaderParams.sharpStrength);
            ui.SliderFloat(shaderParams.sharpStrength, 0.0f, 2.0f, -1, 22, buf.data());
        }

        bool vigOn = (shaderParams.enableVignette != 0);
        if (ui.ToggleSwitch("Vinheta", vigOn)) shaderParams.enableVignette = vigOn ? 1 : 0;
        if (vigOn) {
            std::snprintf(buf.data(), buf.size(), "Forca Vinheta: %.2f", shaderParams.vignetteStrength);
            ui.SliderFloat(shaderParams.vignetteStrength, 0.0f, 1.0f, -1, 22, buf.data());
        }

        bool celOn = (shaderParams.enableCelShading != 0);
        if (ui.ToggleSwitch("Cel-Shading", celOn)) shaderParams.enableCelShading = celOn ? 1 : 0;
        if (celOn) {
            std::snprintf(buf.data(), buf.size(), "Opacidade Cel: %.2f", shaderParams.celOpacity);
            ui.SliderFloat(shaderParams.celOpacity, 0.0f, 1.0f, -1, 22, buf.data());
        }

        bool debandOn = (shaderParams.enableDeband != 0);
        if (ui.ToggleSwitch("Suavizar Degrades (Deband)", debandOn)) shaderParams.enableDeband = debandOn ? 1 : 0;
    }
};

} // namespace WorickB
