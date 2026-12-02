#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <timeapi.h>
#include <immintrin.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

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

    void Init() noexcept {
        if (initialized) return;
        initialized = true;
        QueryPerformanceFrequency(&qpcFreq);
        QueryPerformanceCounter(&lastFrameQpc);
        timeBeginPeriod(1);

        timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (timer == nullptr) {
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        }
        LoadConfig();
    }

    void Shutdown() noexcept {
        if (!initialized) return;
        if (timer != nullptr) {
            CloseHandle(timer);
            timer = nullptr;
        }
        timeEndPeriod(1);
        initialized = false;
    }

    void Tick(HWND gameHwnd) noexcept {
        LARGE_INTEGER nowQpc{};
        QueryPerformanceCounter(&nowQpc);

        if (firstFrame || qpcFreq.QuadPart <= 0) {
            lastFrameQpc = nowQpc;
            firstFrame = false;
            return;
        }

        if (!enabled) {
            lastFrameQpc = nowQpc;
            return;
        }

        bool isFocused = true;
        if (gameHwnd != nullptr) {
            HWND fg = GetForegroundWindow();
            if (fg != gameHwnd) {
                isFocused = (GetAncestor(fg, GA_ROOTOWNER) == gameHwnd);
            }
        }

        const float currentLimit = std::max(10.0f, isFocused ? fpsLimit : fpsLimitBg);
        const LONGLONG targetDelta = static_cast<LONGLONG>(static_cast<double>(qpcFreq.QuadPart) / static_cast<double>(currentLimit));
        const LONGLONG targetQpc = lastFrameQpc.QuadPart + targetDelta;

        if ((nowQpc.QuadPart - lastFrameQpc.QuadPart) > (targetDelta * 3)) {
            lastFrameQpc = nowQpc;
            return;
        }

        WaitUntilTargetQpc(targetQpc);
        QueryPerformanceCounter(&lastFrameQpc);
    }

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

        std::vector<std::string> langs = { "English (EN)", "Portugues (PT-BR)" };
        if (ui.Combo("lim_lang", sharedLang, langs, 180)) saveNeeded = true;
        ui.Separator();

        saveNeeded |= ui.ToggleSwitch(tr.enableLimiter, enabled);

        std::array<char, 32> buf{};
        std::snprintf(buf.data(), buf.size(), "%.1f FPS", fpsLimit);
        saveNeeded |= ui.SliderFloat(fpsLimit, 10.0f, 360.0f, -1, 24, buf.data());
        ui.Tooltip(tr.fpsLimitTip);

        std::snprintf(buf.data(), buf.size(), "%.1f FPS", fpsLimitBg);
        saveNeeded |= ui.SliderFloat(fpsLimitBg, 10.0f, 360.0f, -1, 24, buf.data());
        ui.Tooltip(tr.fpsBgTip);

        ui.Spacing();
        ui.Text(tr.hotkey);
        ui.SameLine();

        if (waitingForKey) {
            ui.Button(tr.pressKey, 230);
            if (ui.IsKeyPressed(VK_ESCAPE)) {
                waitingForKey = false;
            } else {
                for (unsigned int vk = 0x08; vk <= 0xFE; ++vk) {
                    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN) continue;
                    if (ui.IsKeyPressed(vk)) {
                        hotkeyVk = vk;
                        VkToKeyName(vk, hotkeyName);
                        waitingForKey = false;
                        ignoreNextPress = true;
                        saveNeeded = true;
                        break;
                    }
                }
            }
        } else {
            if (ui.Button(hotkeyName, 120)) waitingForKey = true;
            ui.SameLine();
            if (ui.Button(tr.resetDefault, 140)) {
                enabled = true;
                fpsLimit = 40.0f;
                fpsLimitBg = 10.0f;
                hotkeyVk = VK_DELETE;
                hotkeyName = "Delete";
                saveNeeded = true;
            }
        }

        if (saveNeeded) SaveConfig();
    }

private:
    HANDLE timer = nullptr;
    LARGE_INTEGER qpcFreq{};
    LARGE_INTEGER lastFrameQpc{};
    bool initialized = false;
    bool firstFrame = true;

    bool enabled = true;
    float fpsLimit = 40.0f;
    float fpsLimitBg = 10.0f;
    unsigned int hotkeyVk = VK_DELETE;
    std::string hotkeyName = "Delete";
    bool waitingForKey = false;
    bool ignoreNextPress = false;
    std::wstring iniPath;

    static constexpr std::array<UiText, 2> kTexts{{
        { "Enable FPS Limiter", "FPS Limit", "Sets the framerate cap while focused (10-360 FPS).",
          "Background FPS", "Reduces GPU/CPU load when unfocused.", "Toggle Hotkey:", "Press a key... ESC Cancel", "Restore Defaults" },
        { "Ativar Limitador de FPS", "Limite de FPS", "Define o limite com o jogo em foco (10-360 FPS).",
          "FPS em Segundo Plano", "Reduz uso de GPU/CPU fora de foco.", "Tecla de Atalho:", "Pressione uma tecla... ESC", "Restaurar Padrao" }
    }};

    [[nodiscard]] static constexpr const UiText& GetTexts(int lang) noexcept {
        return kTexts.at(static_cast<size_t>(std::clamp(lang, 0, 1)));
    }

    void WaitUntilTargetQpc(LONGLONG targetTicks) const noexcept {
        LARGE_INTEGER nowQpc{};
        QueryPerformanceCounter(&nowQpc);
        if (nowQpc.QuadPart >= targetTicks) return;

        const LONGLONG ticksLeft = targetTicks - nowQpc.QuadPart;
        const LONGLONG threshold = (qpcFreq.QuadPart * 15) / 10000;
        if (timer != nullptr && ticksLeft > threshold) {
            const LONGLONG margin = (qpcFreq.QuadPart * 5) / 10000;
            LARGE_INTEGER dueTime{};
            dueTime.QuadPart = -(((ticksLeft - margin) * 10000000LL) / qpcFreq.QuadPart);
            SetWaitableTimer(timer, &dueTime, 0, nullptr, nullptr, FALSE);
            WaitForSingleObject(timer, INFINITE);
        }
        while (true) {
            QueryPerformanceCounter(&nowQpc);
            if (nowQpc.QuadPart >= targetTicks) break;
            _mm_pause();
        }
    }

    static void VkToKeyName(unsigned int vk, std::string& outName) {
        UINT sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
        if (vk == VK_LEFT || vk == VK_UP || vk == VK_RIGHT || vk == VK_DOWN ||
            vk == VK_PRIOR || vk == VK_NEXT || vk == VK_END || vk == VK_HOME || vk == VK_INSERT || vk == VK_DELETE) {
            sc |= 0x100;
        }
        std::array<char, 32> buf{};
        if (GetKeyNameTextA(static_cast<LONG>(sc << 16), buf.data(), static_cast<int>(buf.size())) > 0) outName = buf.data();
        else outName = "Key";
    }

    void EnsureIniPath() {
        if (!iniPath.empty()) return;
        std::array<wchar_t, MAX_PATH> exe{};
        DWORD len = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
        if (len > 0 && len < exe.size()) {
            std::wstring_view sv(exe.data(), len);
            size_t slash = sv.find_last_of(L"\\/");
            if (slash != std::wstring_view::npos) {
                iniPath.assign(sv.substr(0, slash + 1));
                iniPath.append(L"WorickBSuite.ini");
            }
        }
    }

    void SaveConfig() {
        EnsureIniPath();
        if (iniPath.empty()) return;
        std::array<wchar_t, 32> b1{}, b2{}, bVk{};
        std::swprintf(b1.data(), b1.size(), L"%.1f", fpsLimit);
        std::swprintf(b2.data(), b2.size(), L"%.1f", fpsLimitBg);
        std::swprintf(bVk.data(), bVk.size(), L"%u", hotkeyVk);
        WritePrivateProfileStringW(L"Limiter", L"Enabled", enabled ? L"1" : L"0", iniPath.c_str());
        WritePrivateProfileStringW(L"Limiter", L"FPSLimit", b1.data(), iniPath.c_str());
        WritePrivateProfileStringW(L"Limiter", L"FPSLimitBg", b2.data(), iniPath.c_str());
        WritePrivateProfileStringW(L"Limiter", L"HotkeyVK", bVk.data(), iniPath.c_str());
    }

    void LoadConfig() {
        EnsureIniPath();
        if (iniPath.empty()) return;
        enabled = GetPrivateProfileIntW(L"Limiter", L"Enabled", 1, iniPath.c_str()) != 0;
        std::array<wchar_t, 32> b1{}, b2{};
        GetPrivateProfileStringW(L"Limiter", L"FPSLimit", L"40.0", b1.data(), static_cast<DWORD>(b1.size()), iniPath.c_str());
        GetPrivateProfileStringW(L"Limiter", L"FPSLimitBg", L"10.0", b2.data(), static_cast<DWORD>(b2.size()), iniPath.c_str());
        fpsLimit = std::clamp(std::wcstof(b1.data(), nullptr), 10.0f, 360.0f);
        fpsLimitBg = std::clamp(std::wcstof(b2.data(), nullptr), 10.0f, 360.0f);
        hotkeyVk = GetPrivateProfileIntW(L"Limiter", L"HotkeyVK", VK_DELETE, iniPath.c_str());
        VkToKeyName(hotkeyVk, hotkeyName);
    }
};

} // namespace WorickB
