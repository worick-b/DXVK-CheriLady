#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>

#include "ShawarmaUI_VK.h"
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
        LoadConfig();

        running.store(true, std::memory_order_release);
        workerThread = std::thread([this]() { SensorWorkerLoop(); });
    }

    void Shutdown() {
        if (!initialized) return;
        running.store(false, std::memory_order_release);
        if (workerThread.joinable()) workerThread.join();
        initialized = false;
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
        const float osdW = compactMode ? 245.0f : 220.0f;
        if (posX < 0.0f) posX = std::max(16.0f, screenW - osdW - 16.0f);

        ui.SetCursorPos(static_cast<int>(posX), static_cast<int>(posY));
        const uint8_t savedAlpha = ui.style.panelBg.a;
        const uint8_t savedBorderA = ui.style.border.a;
        ui.style.panelBg.a = static_cast<uint8_t>(std::clamp(bgAlpha, 0.0f, 0.9f) * 255.0f);
        if (bgAlpha <= 0.01f) ui.style.border.a = 0;

        {
            auto panel = ui.Panel("", {}, static_cast<int>(osdW));
            RenderOsdLines(ui);
        }

        ui.style.panelBg.a = savedAlpha;
        ui.style.border.a = savedBorderA;
    }

    void DrawSettingsUI(ShawarmaUI::Context& ui, int& sharedLang) {
        const auto& tr = GetTexts(sharedLang);
        bool saveNeeded = false;

        if (ui.Button(tr.langLabel, 180)) {
            sharedLang = (sharedLang == 0) ? 1 : 0;
            saveNeeded = true;
        }

        if (ui.ToggleSwitch(tr.showOsd, showOsd)) {
            saveNeeded = true;
            if (showOsd) { frameCounter = 0; lastFrameTime = std::chrono::steady_clock::now(); }
        }
        saveNeeded |= ui.ToggleSwitch(tr.compactMode, compactMode);

        std::array<char, 48> buf{};
        std::snprintf(buf.data(), buf.size(), "%s: %.2f", tr.bgAlpha.data(), bgAlpha);
        saveNeeded |= ui.SliderFloat(bgAlpha, 0.0f, 0.9f, -1, 24, buf.data());

        const float screenW = static_cast<float>(std::max(320, ui.GetClientWidth()));
        const float screenH = static_cast<float>(std::max(240, ui.GetClientHeight()));
        const float osdW = compactMode ? 245.0f : 220.0f;
        const float osdH = compactMode ? 58.0f : 104.0f;

        std::snprintf(buf.data(), buf.size(), "%s: %.0f px", tr.posX.data(), posX);
        saveNeeded |= ui.SliderFloat(posX, 0.0f, std::max(0.0f, screenW - osdW), -1, 24, buf.data());

        std::snprintf(buf.data(), buf.size(), "%s: %.0f px", tr.posY.data(), posY);
        saveNeeded |= ui.SliderFloat(posY, 0.0f, std::max(0.0f, screenH - osdH), -1, 24, buf.data());

        const float rightX = std::max(16.0f, screenW - osdW - 16.0f);
        const float bottomY = std::max(16.0f, screenH - osdH - 16.0f);

        if (ui.Button(tr.topLeft, 85))  { posX = 16.0f;  posY = 16.0f;   saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.topRight, 85)) { posX = rightX; posY = 16.0f;   saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botLeft, 85))  { posX = 16.0f;  posY = bottomY; saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botRight, 85)) { posX = rightX; posY = bottomY; saveNeeded = true; }

        if (saveNeeded) SaveConfig();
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
        const float cpu = cpuUsage.load(std::memory_order_relaxed);
        const float gpu = gpuUsage.load(std::memory_order_relaxed);
        const uint64_t vram = vramMb.load(std::memory_order_relaxed);
        const uint64_t ramSys = ramSysMb.load(std::memory_order_relaxed);
        const uint64_t ramProc = ramProcMb.load(std::memory_order_relaxed);

        std::array<char, 96> lineBuf{};
        if (compactMode) {
            std::snprintf(lineBuf.data(), lineBuf.size(), "%s  %.0f FPS (%.1f ms)", apiName.c_str(), measuredFps, measuredMs);
            ui.TextColored(ShawarmaUI::Color(242, 140, 166, 255), lineBuf.data());
            std::snprintf(lineBuf.data(), lineBuf.size(), "CPU: %.0f%%  |  GPU: %.0f%%", cpu, gpu);
            ui.TextColored(ShawarmaUI::Color(255, 175, 65, 255), lineBuf.data());
        } else {
            std::snprintf(lineBuf.data(), lineBuf.size(), "GPU:   %.0f %%  (%" PRIu64 " MB)", gpu, vram);
            ui.TextColored(ShawarmaUI::Color(90, 230, 110, 255), lineBuf.data());
            std::snprintf(lineBuf.data(), lineBuf.size(), "CPU:   %.0f %%", cpu);
            ui.TextColored(ShawarmaUI::Color(85, 195, 255, 255), lineBuf.data());
            std::snprintf(lineBuf.data(), lineBuf.size(), "RAM:   %" PRIu64 " MB  (%" PRIu64 " MB)", ramSys, ramProc);
            ui.TextColored(ShawarmaUI::Color(255, 175, 65, 255), lineBuf.data());
            std::snprintf(lineBuf.data(), lineBuf.size(), "%s:  %.0f FPS  (%.1f ms)", apiName.c_str(), measuredFps, measuredMs);
            ui.TextColored(ShawarmaUI::Color(246, 243, 244, 255), lineBuf.data());
        }
    }

    void SaveConfig() const {
        std::ofstream out(std::filesystem::current_path() / "WorickBSuite.cfg", std::ios::trunc);
        if (out.is_open()) {
            out << showOsd << ' ' << compactMode << ' ' << bgAlpha << ' ' << posX << ' ' << posY << '\n';
        }
    }

    void LoadConfig() {
        std::ifstream in(std::filesystem::current_path() / "WorickBSuite.cfg");
        if (in.is_open()) {
            in >> showOsd >> compactMode >> bgAlpha >> posX >> posY;
            bgAlpha = std::clamp(bgAlpha, 0.0f, 0.9f);
            posY = std::max(0.0f, posY);
        }
    }
};

} // namespace WorickB
