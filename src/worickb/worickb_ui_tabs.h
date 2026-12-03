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

    static std::string FormatCurve(float curve, float intensity) {
        std::string res = FormatParam("Curva Contraste", curve);
        res += "  (";
        res += FormatParam("Int", intensity);
        res += ')';
        return res;
    }

    static void DrawShaderTab(ShawarmaUI::Context& ui, WorickBShaderParams& params, bool& enabled) {
        ui.ToggleSwitch("Ativar Pos-Processamento WorickB", enabled);

        bool dbgMask = (params.debugSkinMask != 0);
        if (ui.ToggleSwitch("Visualizar Mascara de Pele (Debug)", dbgMask)) {
            params.debugSkinMask = dbgMask ? 1 : 0;
        }
        ui.Separator();

        ui.SliderFloat(params.defogStrength, 0.0f, 1.0f, -1, 22,
            FormatParam("Neutralizar Tons (Defog)", params.defogStrength).c_str());

        ui.SliderFloat(params.colorVibrancy, 0.8f, 1.5f, -1, 22,
            FormatParam("Vivacidade Cores", params.colorVibrancy).c_str());

        ui.SliderFloat(params.skinProtection, 0.0f, 1.0f, -1, 22,
            FormatParam("Protecao de Pele", params.skinProtection).c_str());

        ui.SliderFloat(params.fCurve, 1.0f, 3.0f, -1, 22,
            FormatCurve(params.fCurve, params.fIntensity).c_str());

        bool aaOn = (params.enableAA != 0);
        if (ui.ToggleSwitch("Anti-Aliasing (FXAA)", aaOn)) {
            params.enableAA = aaOn ? 1 : 0;
        }
        if (aaOn) {
            ui.SliderFloat(params.aaStrength, 0.0f, 1.0f, -1, 22,
                FormatParam("Forca FXAA", params.aaStrength).c_str());
        }

        bool sharpOn = (params.enableSharp != 0);
        if (ui.ToggleSwitch("Nitidez Adaptativa (CAS)", sharpOn)) {
            params.enableSharp = sharpOn ? 1 : 0;
        }
        if (sharpOn) {
            ui.SliderFloat(params.sharpStrength, 0.0f, 2.0f, -1, 22,
                FormatParam("Forca CAS", params.sharpStrength).c_str());
        }

        bool vigOn = (params.enableVignette != 0);
        if (ui.ToggleSwitch("Vinheta", vigOn)) {
            params.enableVignette = vigOn ? 1 : 0;
        }
        if (vigOn) {
            ui.SliderFloat(params.vignetteStrength, 0.0f, 1.0f, -1, 22,
                FormatParam("Forca Vinheta", params.vignetteStrength).c_str());
        }

        bool celOn = (params.enableCelShading != 0);
        if (ui.ToggleSwitch("Cel-Shading", celOn)) {
            params.enableCelShading = celOn ? 1 : 0;
        }
        if (celOn) {
            ui.SliderFloat(params.celOpacity, 0.0f, 1.0f, -1, 22,
                FormatParam("Opacidade Cel", params.celOpacity).c_str());
        }

        bool debandOn = (params.enableDeband != 0);
        if (ui.ToggleSwitch("Suavizar Degrades (Deband)", debandOn)) {
            params.enableDeband = debandOn ? 1 : 0;
        }
    }

    static void DrawMainMenu(
        ShawarmaUI::Context& ui,
        WorickBShaderParams& params,
        FPSLimiter& limiter,
        PerformanceMonitor& monitor,
        bool& shaderEnabled,
        int& activeTab,
        int sharedLang)
    {
        ui.SetCursorPos(24, 24);
        auto mainPanel = ui.Panel("WORICKB SUITE - VULKAN EDITION", {}, 420);

        std::vector<std::string> tabs = { "Shader", "Limitador", "Monitor", "Visual" };
        ui.TabBar(activeTab, tabs, 28);
        ui.Separator();

        if (activeTab == 0) {
            DrawShaderTab(ui, params, shaderEnabled);
        } else if (activeTab == 1) {
            limiter.DrawUI(ui, sharedLang);
        } else if (activeTab == 2) {
            monitor.DrawSettingsUI(ui, sharedLang);
        } else if (activeTab == 3) {
            if (ui.Button("Alternar Tema da UI", -1, 30)) {
                ui.CycleTheme();
            }
            ui.Spacing();
            ui.TextColored(ui.style.textDim, "Atalho Menu: HOME ou INSERT");
            ui.TextColored(ui.style.textDim, "Atalho Limitador: DELETE | Monitor: F9");
        }
    }
};

} // namespace WorickB
