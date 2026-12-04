#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>

#include "ShawarmaUI_VK.h"
#include "worickb_config.h"
#include "worickb_sensors.h"

namespace WorickB {

class PerformanceMonitor {
public:
    struct UiText {
        std::string_view langLabel;
        std::string_view showOsd;
        std::string_view compactMode;
        std::string_view bgAlpha;
        std::string_view posX;
        std::string_view posY;
        std::string_view topLeft;
        std::string_view topRight;
        std::string_view botLeft;
        std::string_view botRight;
    };

    void Init(std::string_view apiLabel = "DXVK") {
        if (initialized) return;
        initialized = true;
        apiName = std::string(apiLabel);
        lastFrameTime = std::chrono::steady_clock::now();

        running.store(true, std::memory_order_release);
        workerThread = std::thread([this]() { SensorWorkerLoop(); });
    }

    void Shutdown() {
        if (!initialized) return;
        running.store(false, std::memory_order_release);
        if (workerThread.joinable()) workerThread.join();
        initialized = false;
    }

    void ApplyConfig(const SuiteConfig& cfg) noexcept {
        showOsd = cfg.showOsd;
        compactMode = cfg.compactMode;
        bgAlpha = cfg.bgAlpha;
        posX = cfg.posX;
        posY = cfg.posY;
    }

    void SyncToConfig(SuiteConfig& cfg) const noexcept {
        cfg.showOsd = showOsd;
        cfg.compactMode = compactMode;
        cfg.bgAlpha = bgAlpha;
        cfg.posX = posX;
        cfg.posY = posY;
    }

    bool UpdateHotkey(const ShawarmaUI::Context& ui, SuiteConfig& cfg) {
        if (ui.IsKeyPressed(0x78)) { // 0x78 = VK_F9
            showOsd = !showOsd;
            if (showOsd) {
                frameCounter = 0;
                lastFrameTime = std::chrono::steady_clock::now();
            }
            SyncToConfig(cfg);
            cfg.Save();
            return true;
        }
        return false;
    }

    void OnFramePresented() noexcept {
        if (!showOsd) return;
        ++frameCounter;

        const auto now = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration<double>(now - lastFrameTime).count();
        if (elapsed >= 0.5) {
            measuredFps = static_cast<float>(static_cast<double>(frameCounter) / elapsed);
            measuredMs = (measuredFps > 0.0f) ? (1000.0f / measuredFps) : 0.0f;
            frameCounter = 0;
            lastFrameTime = now;
        }
    }

    void SetVramUsageMb(uint64_t currentVramMb) noexcept {
        vramMb.store(currentVramMb, std::memory_order_relaxed);
    }

    void DrawOSD(ShawarmaUI::Context& ui) {
        if (!showOsd) return;

        const float screenW = static_cast<float>(std::max(320, ui.GetClientWidth()));
        const float screenH = static_cast<float>(std::max(240, ui.GetClientHeight()));
        const float osdW = GetOsdActualWidth(ui);
        const float osdH = GetOsdActualHeight(ui);

        if (posX < 0.0f) posX = std::max(16.0f, screenW - osdW - 16.0f);
        posX = std::clamp(posX, 0.0f, std::max(0.0f, screenW - osdW));
        posY = std::clamp(posY, 0.0f, std::max(0.0f, screenH - osdH));

        ui.SetCursorPos(static_cast<int>(std::round(posX)), static_cast<int>(std::round(posY)));
        const uint8_t savedAlpha = ui.style.panelBg.a;
        const uint8_t savedBorderA = ui.style.border.a;
        ui.style.panelBg.a = static_cast<uint8_t>(std::clamp(bgAlpha, 0.0f, 0.9f) * 255.0f);
        if (bgAlpha <= 0.01f) ui.style.border.a = 0;

        {
            const int baseW = compactMode ? 248 : 236;
            auto panel = ui.Panel("", {}, baseW);
            RenderOsdLines(ui);
        }

        ui.style.panelBg.a = savedAlpha;
        ui.style.border.a = savedBorderA;
    }

    bool DrawSettingsUI(ShawarmaUI::Context& ui, SuiteConfig& cfg) {
        const auto& tr = GetTexts(cfg.lang);
        bool saveNeeded = false;

        if (ui.Button(tr.langLabel, 180)) {
            cfg.lang = (cfg.lang == 0) ? 1 : 0;
            saveNeeded = true;
        }

        if (ui.ToggleSwitch(tr.showOsd, showOsd)) {
            saveNeeded = true;
            if (showOsd) { frameCounter = 0; lastFrameTime = std::chrono::steady_clock::now(); }
        }
        saveNeeded |= ui.ToggleSwitch(tr.compactMode, compactMode);

        saveNeeded |= ui.SliderFloat(bgAlpha, 0.0f, 0.9f, -1, 24, FormatFloat2(tr.bgAlpha, bgAlpha).c_str());

        const float screenW = static_cast<float>(std::max(320, ui.GetClientWidth()));
        const float screenH = static_cast<float>(std::max(240, ui.GetClientHeight()));
        const float osdW = GetOsdActualWidth(ui);
        const float osdH = GetOsdActualHeight(ui);
        const float maxX = std::max(0.0f, screenW - osdW);
        const float maxY = std::max(0.0f, screenH - osdH);

        saveNeeded |= ui.SliderFloat(posX, 0.0f, maxX, -1, 24, FormatPx(tr.posX, posX).c_str());
        saveNeeded |= ui.SliderFloat(posY, 0.0f, maxY, -1, 24, FormatPx(tr.posY, posY).c_str());

        const float margin = 16.0f;
        const float rightX = std::max(margin, screenW - osdW - margin);
        const float bottomY = std::max(margin, screenH - osdH - margin);

        if (ui.Button(tr.topLeft, 85))  { posX = margin; posY = margin;  saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.topRight, 85)) { posX = rightX; posY = margin;  saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botLeft, 85))  { posX = margin; posY = bottomY; saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botRight, 85)) { posX = rightX; posY = bottomY; saveNeeded = true; }

        if (saveNeeded) {
            SyncToConfig(cfg);
            cfg.Save();
        }
        return saveNeeded;
    }

private:
    std::thread workerThread;
    std::atomic<bool> running{ false };
    std::atomic<float> cpuUsage{ 0.0f };
    std::atomic<float> gpuUsage{ 0.0f };
    std::atomic<uint64_t> ramSysMb{ 0 };
    std::atomic<uint64_t> ramProcMb{ 0 };
    std::atomic<uint64_t> vramMb{ 0 };

    std::chrono::steady_clock::time_point lastFrameTime{};
    uint32_t frameCounter = 0;
    float measuredFps = 0.0f;
    float measuredMs = 0.0f;

    bool initialized = false;
    bool showOsd = true;
    bool compactMode = false;
    float bgAlpha = 0.0f;
    float posX = -1.0f;
    float posY = 16.0f;
    std::string apiName = "DXVK";

    static constexpr std::array<UiText, 2> kTexts{{
        { "Language: English", "Show On-Screen Monitor", "Compact Mode", "Background Opacity",
          "Horizontal Pos", "Vertical Pos", "Top Left", "Top Right", "Bot Left", "Bot Right" },
        { "Idioma: Portugues", "Mostrar Monitor na Tela", "Modo Compacto", "Opacidade Fundo",
          "Posicao Horizontal", "Posicao Vertical", "Sup. Esq", "Sup. Dir", "Inf. Esq", "Inf. Dir" }
    }};

    [[nodiscard]] float GetOsdActualWidth(const ShawarmaUI::Context& ui) const noexcept {
        const float baseW = compactMode ? 248.0f : 236.0f;
        return std::round(baseW * ui.dpiScale);
    }

    [[nodiscard]] float GetOsdActualHeight(const ShawarmaUI::Context& ui) const noexcept {
        const int lines = compactMode ? 2 : 4;
        const float pad = std::round(12.0f * ui.dpiScale);
        const float lineH = std::round(20.0f * ui.dpiScale);
        const float spacing = std::round(static_cast<float>(ui.style.itemSpacingY) * ui.dpiScale);
        return (pad * 2.0f) + (lines * lineH) + ((lines - 1) * spacing);
    }

    [[nodiscard]] static std::string FormatFloat2(std::string_view label, float val) {
        int scaled = static_cast<int>(std::lround(val * 100.0f));
        int frac = std::abs(scaled % 100);
        std::string res(label);
        res += ": ";
        res += std::to_string(scaled / 100);
        res += '.';
        if (frac < 10) res += '0';
        res += std::to_string(frac);
        return res;
    }

    [[nodiscard]] static std::string FormatPx(std::string_view label, float val) {
        std::string res(label);
        res += ": ";
        res += std::to_string(static_cast<int>(std::lround(val)));
        res += " px";
        return res;
    }

    [[nodiscard]] static std::string FormatFloat1(float val) {
        int scaled = static_cast<int>(std::lround(val * 10.0f));
        std::string res = std::to_string(scaled / 10);
        res += '.';
        res += std::to_string(std::abs(scaled % 10));
        return res;
    }

    [[nodiscard]] static constexpr const UiText& GetTexts(int lang) noexcept {
        return kTexts.at(static_cast<size_t>(std::clamp(lang, 0, 1)));
    }

    void SensorWorkerLoop() {
        SystemSensors sensors;
        while (running.load(std::memory_order_acquire)) {
            if (showOsd) {
                const auto snap = sensors.Poll();
                cpuUsage.store(snap.cpuUsage, std::memory_order_relaxed);
                gpuUsage.store(snap.gpuUsage, std::memory_order_relaxed);
                ramSysMb.store(snap.ramSysMb, std::memory_order_relaxed);
                ramProcMb.store(snap.ramProcMb, std::memory_order_relaxed);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }

    void RenderOsdLines(ShawarmaUI::Context& ui) const {
        const int cpu = static_cast<int>(std::lround(cpuUsage.load(std::memory_order_relaxed)));
        const int gpu = static_cast<int>(std::lround(gpuUsage.load(std::memory_order_relaxed)));
        const uint64_t vram = vramMb.load(std::memory_order_relaxed);
        const uint64_t ramSys = ramSysMb.load(std::memory_order_relaxed);
        const uint64_t ramProc = ramProcMb.load(std::memory_order_relaxed);
        const int fps = static_cast<int>(std::lround(measuredFps));
        const bool useShadow = (bgAlpha < 0.35f);

        if (compactMode) {
            std::string l1 = apiName + "  " + std::to_string(fps) + " FPS (" + FormatFloat1(measuredMs) + " ms)";
            ui.TextColored(ui.style.accent, l1, useShadow);
            std::string l2 = "CPU: " + std::to_string(cpu) + "%  |  GPU: " + std::to_string(gpu) + "%";
            ui.TextColored(ShawarmaUI::Color(255, 175, 65, 255), l2, useShadow);
        } else {
            std::string l1 = "GPU:   " + std::to_string(gpu) + " %  (" + std::to_string(vram) + " MB)";
            ui.TextColored(ShawarmaUI::Color(90, 230, 110, 255), l1, useShadow);
            std::string l2 = "CPU:   " + std::to_string(cpu) + " %";
            ui.TextColored(ShawarmaUI::Color(85, 195, 255, 255), l2, useShadow);
            std::string l3 = "RAM:   " + std::to_string(ramSys) + " MB  (" + std::to_string(ramProc) + " MB)";
            ui.TextColored(ShawarmaUI::Color(255, 175, 65, 255), l3, useShadow);
            std::string l4 = apiName + ":  " + std::to_string(fps) + " FPS  (" + FormatFloat1(measuredMs) + " ms)";
            ui.TextColored(ShawarmaUI::Color(246, 243, 244, 255), l4, useShadow);
        }
    }
};

} // namespace WorickB

