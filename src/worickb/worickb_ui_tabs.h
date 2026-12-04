#pragma once

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "worickb_shader_params.h"
#include "ShawarmaUI_VK.h"
#include "worickb_limiter.h"
#include "worickb_monitor.h"

namespace WorickB {

class UIRenderer {
public:
    static std::string FormatParam(std::string_view label, float val) {
        int scaled = static_cast<int>(std::lround(val * 100.0f));
        int whole = scaled / 100;
        int frac = std::abs(scaled % 100);

        std::string res(label);
        res += ": ";
        res += std::to_string(whole);
        res += '.';
        if (frac < 10) res += '0';
        res += std::to_string(frac);
        return res;
    }

    static std::string FormatCurve(float curve, float intensity, bool isEn) {
        std::string res = FormatParam(isEn ? "Contrast Curve" : "Curva Contraste", curve);
        res += "  (";
        res += FormatParam("Int", intensity);
        res += ')';
        return res;
    }

    static void DrawShaderTab(ShawarmaUI::Context& ui, WorickBShaderParams& params, bool& enabled, SuiteConfig& cfg, bool isEn) {
        bool saveNeeded = false;
        saveNeeded |= ui.ToggleSwitch(isEn ? "Enable WorickB Post-Processing" : "Ativar Pos-Processamento WorickB", enabled);

        bool dbgMask = (params.debugSkinMask != 0);
        if (ui.ToggleSwitch(isEn ? "View Skin Mask (Debug)" : "Visualizar Mascara de Pele (Debug)", dbgMask)) {
            params.debugSkinMask = dbgMask ? 1 : 0;
        }
        ui.Separator();

        saveNeeded |= ui.SliderFloat(params.defogStrength, 0.0f, 1.0f, -1, 22,
            FormatParam(isEn ? "Neutralize Tones (Defog)" : "Neutralizar Tons (Defog)", params.defogStrength).c_str());

        saveNeeded |= ui.SliderFloat(params.colorVibrancy, 0.8f, 1.5f, -1, 22,
            FormatParam(isEn ? "Color Vibrancy" : "Vivacidade Cores", params.colorVibrancy).c_str());

        saveNeeded |= ui.SliderFloat(params.skinProtection, 0.0f, 1.0f, -1, 22,
            FormatParam(isEn ? "Skin Protection" : "Protecao de Pele", params.skinProtection).c_str());

        saveNeeded |= ui.SliderFloat(params.fCurve, 1.0f, 3.0f, -1, 22,
            FormatCurve(params.fCurve, params.fIntensity, isEn).c_str());

        bool aaOn = (params.enableAA != 0);
        if (ui.ToggleSwitch("Anti-Aliasing (FXAA)", aaOn)) {
            params.enableAA = aaOn ? 1 : 0;
            saveNeeded = true;
        }
        if (aaOn) {
            saveNeeded |= ui.SliderFloat(params.aaStrength, 0.0f, 1.0f, -1, 22,
                FormatParam(isEn ? "FXAA Strength" : "Forca FXAA", params.aaStrength).c_str());
        }

        bool sharpOn = (params.enableSharp != 0);
        if (ui.ToggleSwitch(isEn ? "Adaptive Sharpening (CAS)" : "Nitidez Adaptativa (CAS)", sharpOn)) {
            params.enableSharp = sharpOn ? 1 : 0;
            saveNeeded = true;
        }
        if (sharpOn) {
            saveNeeded |= ui.SliderFloat(params.sharpStrength, 0.0f, 2.0f, -1, 22,
                FormatParam(isEn ? "CAS Strength" : "Forca CAS", params.sharpStrength).c_str());
        }

        bool vigOn = (params.enableVignette != 0);
        if (ui.ToggleSwitch(isEn ? "Vignette" : "Vinheta", vigOn)) {
            params.enableVignette = vigOn ? 1 : 0;
            saveNeeded = true;
        }
        if (vigOn) {
            saveNeeded |= ui.SliderFloat(params.vignetteStrength, 0.0f, 1.0f, -1, 22,
                FormatParam(isEn ? "Vignette Strength" : "Forca Vinheta", params.vignetteStrength).c_str());
        }

        bool celOn = (params.enableCelShading != 0);
        if (ui.ToggleSwitch("Cel-Shading", celOn)) {
            params.enableCelShading = celOn ? 1 : 0;
            saveNeeded = true;
        }
        if (celOn) {
            saveNeeded |= ui.SliderFloat(params.celOpacity, 0.0f, 1.0f, -1, 22,
                FormatParam(isEn ? "Cel Opacity" : "Opacidade Cel", params.celOpacity).c_str());
        }

        bool debandOn = (params.enableDeband != 0);
        if (ui.ToggleSwitch(isEn ? "Smooth Gradients (Deband)" : "Suavizar Degrades (Deband)", debandOn)) {
            params.enableDeband = debandOn ? 1 : 0;
            saveNeeded = true;
        }

        ui.Spacing();
        if (ui.Button(isEn ? "Restore Shader Defaults" : "Restaurar Padrao Shader", -1, 28)) {
            enabled = true;
            params = WorickBShaderParams{};
            saveNeeded = true;
        }

        if (saveNeeded) {
            cfg.shaderEnabled = enabled;
            cfg.shader = params;
            cfg.Save();
        }
    }

    static void DrawMainMenu(
        ShawarmaUI::Context& ui,
        WorickBShaderParams& params,
        FPSLimiter& limiter,
        PerformanceMonitor& monitor,
        bool& shaderEnabled,
        int& activeTab,
        SuiteConfig& cfg)
    {
        const bool isEn = (cfg.lang == 0);
        ui.SetCursorPos(24, 24);
        auto mainPanel = ui.Panel("SHAWARMAUI - VULKAN EDITION", ui.style.accent, 420);

        std::vector<std::string> tabs = isEn
            ? std::vector<std::string>{ "Shader", "Limiter", "Monitor", "Visual" }
            : std::vector<std::string>{ "Shader", "Limitador", "Monitor", "Visual" };
        ui.TabBar(activeTab, tabs, 28);
        ui.Separator();

        if (activeTab == 0) {
            DrawShaderTab(ui, params, shaderEnabled, cfg, isEn);
        } else if (activeTab == 1) {
            limiter.DrawUI(ui, cfg);
        } else if (activeTab == 2) {
            monitor.DrawSettingsUI(ui, cfg);
        } else if (activeTab == 3) {
            static bool waitingShotKey = false;
            std::string themeBtn = isEn ? "Theme: " : "Tema: ";
            themeBtn += ui.GetCurrentThemeName();
            if (ui.Button(themeBtn, -1, 30)) {
                ui.CycleTheme();
                cfg.theme = static_cast<int>(ui.currentTheme);
                cfg.Save();
            }

            ui.Separator();
            ui.Text(isEn ? "Screenshot Hotkey:" : "Tecla de Screenshot:");
            ui.SameLine();
            if (waitingShotKey) {
                ui.Button(isEn ? "Press key... ESC" : "Pressione tecla... ESC", 210);
                const unsigned int pressed = ui.GetFirstKeyPressed();
                if (pressed == 0x1B) {
                    waitingShotKey = false;
                } else if (pressed != 0 && !FPSLimiter::IsModifierKey(pressed)) {
                    cfg.screenshotKeyVk = pressed;
                    waitingShotKey = false;
                    cfg.Save();
                }
            } else {
                if (ui.Button(FPSLimiter::ResolveKeyName(cfg.screenshotKeyVk), 120)) {
                    waitingShotKey = true;
                }
                ui.SameLine();
                if (ui.Button(isEn ? "Reset Key" : "Resetar Tecla", 110)) {
                    cfg.screenshotKeyVk = 0x2C;
                    cfg.Save();
                }
            }

            ui.Separator();
            ui.TextColored(ui.style.textDim, isEn ? "Menu Hotkey: HOME or INSERT" : "Atalho Menu: HOME ou INSERT");
            ui.TextColored(ui.style.textDim, isEn ? "Limiter Hotkey: DELETE | Monitor: F9" : "Atalho Limitador: DELETE | Monitor: F9");
        }
    }
};

} // namespace WorickB
