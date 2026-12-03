#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "ShawarmaUI_VK.h"

namespace WorickB {

class FPSLimiter {
public:
    struct UiText {
        std::string_view enableLimiter;
        std::string_view fpsLimit;
        std::string_view fpsLimitTip;
        std::string_view fpsBg;
        std::string_view fpsBgTip;
        std::string_view hotkey;
        std::string_view pressKey;
        std::string_view resetDefault;
    };

    void Init() noexcept;
    void Shutdown() noexcept;
    void Tick(void* nativeWindowHandle) noexcept;

    void UpdateHotkey(const ShawarmaUI::Context& ui) noexcept {
        if (ignoreNextPress) {
            if (!ui.IsKeyDown(hotkeyVk)) ignoreNextPress = false;
            return;
        }
        if (hotkeyVk != 0 && !waitingForKey && ui.IsKeyPressed(hotkeyVk)) {
            enabled = !enabled;
            SaveConfig();
        }
    }

    void DrawUI(ShawarmaUI::Context& ui, int& sharedLang) {
        const auto& tr = GetTexts(sharedLang);
        bool saveNeeded = false;

        if (ui.Button(sharedLang == 0 ? "Language: English" : "Idioma: Portugues", 180)) {
            sharedLang = (sharedLang == 0) ? 1 : 0;
            saveNeeded = true;
        }
        ui.Separator();

        saveNeeded |= ui.ToggleSwitch(tr.enableLimiter, enabled);

        saveNeeded |= ui.SliderFloat(fpsLimit, 10.0f, 360.0f, -1, 24, FormatFps(fpsLimit).c_str());
        ui.Tooltip(tr.fpsLimitTip);

        saveNeeded |= ui.SliderFloat(fpsLimitBg, 10.0f, 360.0f, -1, 24, FormatFps(fpsLimitBg).c_str());
        ui.Tooltip(tr.fpsBgTip);

        ui.Spacing();
        ui.Text(tr.hotkey);
        ui.SameLine();

        if (waitingForKey) {
            ui.Button(tr.pressKey, 230);
            const unsigned int pressed = ui.GetFirstKeyPressed();
            if (pressed == 0x1B) {
                waitingForKey = false;
            } else if (pressed != 0 && !IsModifierKey(pressed)) {
                hotkeyVk = pressed;
                hotkeyName = ResolveKeyName(pressed);
                waitingForKey = false;
                ignoreNextPress = true;
                saveNeeded = true;
            }
        } else {
            if (ui.Button(hotkeyName, 120)) waitingForKey = true;
            ui.SameLine();
            if (ui.Button(tr.resetDefault, 140)) {
                enabled = true;
                fpsLimit = 40.0f;
                fpsLimitBg = 10.0f;
                hotkeyVk = 0x2E;
                hotkeyName = "Delete";
                saveNeeded = true;
            }
        }

        if (saveNeeded) SaveConfig();
    }

private:
    struct PlatformState;
    PlatformState* platform = nullptr;

    bool initialized = false;
    bool firstFrame = true;
    bool enabled = true;
    float fpsLimit = 40.0f;
    float fpsLimitBg = 10.0f;
    unsigned int hotkeyVk = 0x2E;
    std::string hotkeyName = "Delete";
    bool waitingForKey = false;
    bool ignoreNextPress = false;

    static constexpr std::array<UiText, 2> kTexts{{
        { "Enable FPS Limiter", "FPS Limit", "Sets the framerate cap while focused (10-360 FPS).",
          "Background FPS", "Reduces GPU/CPU load when unfocused.", "Toggle Hotkey:", "Press a key... ESC Cancel", "Restore Defaults" },
        { "Ativar Limitador de FPS", "Limite de FPS", "Define o limite com o jogo em foco (10-360 FPS).",
          "FPS em Segundo Plano", "Reduz uso de GPU/CPU fora de foco.", "Tecla de Atalho:", "Pressione uma tecla... ESC", "Restaurar Padrao" }
    }};

    [[nodiscard]] static std::string FormatFps(float val) {
        int scaled = static_cast<int>(std::lround(val * 10.0f));
        std::string res = std::to_string(scaled / 10);
        res += '.';
        res += std::to_string(std::abs(scaled % 10));
        res += " FPS";
        return res;
    }

    [[nodiscard]] static constexpr const UiText& GetTexts(int lang) noexcept {
        return kTexts.at(static_cast<size_t>(std::clamp(lang, 0, 1)));
    }

    [[nodiscard]] static constexpr bool IsModifierKey(unsigned int vk) noexcept {
        return vk == 0x10 || vk == 0x11 || vk == 0x12 || vk == 0x5B || vk == 0x5C;
    }

    [[nodiscard]] static std::string ResolveKeyName(unsigned int vk);

    void SaveConfig() const {
        std::ofstream out(std::filesystem::current_path() / "WorickBLimiter.cfg", std::ios::trunc);
        if (out.is_open()) {
            out << enabled << ' ' << fpsLimit << ' ' << fpsLimitBg << ' ' << hotkeyVk << '\n';
        }
    }

    void LoadConfig() {
        std::ifstream in(std::filesystem::current_path() / "WorickBLimiter.cfg");
        if (in.is_open()) {
            in >> enabled >> fpsLimit >> fpsLimitBg >> hotkeyVk;
            fpsLimit = std::clamp(fpsLimit, 10.0f, 360.0f);
            fpsLimitBg = std::clamp(fpsLimitBg, 10.0f, 360.0f);
            hotkeyName = ResolveKeyName(hotkeyVk);
        }
    }
};

} // namespace WorickB
