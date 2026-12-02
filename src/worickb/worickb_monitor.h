#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <dxgi1_4.h>
#include <pdh.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "ShawarmaUI_VK.h"

namespace WorickB {

class PerformanceMonitor {
public:
    struct UiText {
        std::string_view langBtn;
        std::string_view showOsd;
        std::string_view compactMode;
        std::string_view bgAlpha;
        std::string_view posX;
        std::string_view posY;
        std::string_view quickCorners;
        std::string_view topLeft;
        std::string_view topRight;
        std::string_view botLeft;
        std::string_view botRight;
        std::string_view hotkey;
        std::string_view pressKey;
        std::string_view resetDefault;
    };

    void Init(std::string_view apiLabel = "DXVK") {
        if (initialized) return;
        initialized = true;
        apiName = std::string(apiLabel);
        QueryPerformanceFrequency(&qpcFreq);
        QueryPerformanceCounter(&lastFrameQpc);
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
        if (!showOsd || qpcFreq.QuadPart <= 0) return;
        frameCounter++;

        LARGE_INTEGER nowQpc{};
        QueryPerformanceCounter(&nowQpc);
        const LONGLONG elapsed = nowQpc.QuadPart - lastFrameQpc.QuadPart;
        if (elapsed >= (qpcFreq.QuadPart / 2)) {
            const double sec = static_cast<double>(elapsed) / static_cast<double>(qpcFreq.QuadPart);
            measuredFps = static_cast<float>(static_cast<double>(frameCounter) / sec);
            measuredMs = (measuredFps > 0.0f) ? (1000.0f / measuredFps) : 0.0f;
            frameCounter = 0;
            lastFrameQpc = nowQpc;
        }
    }

    void UpdateHotkey(const ShawarmaUI::Context& ui) {
        if (ignoreNextPress) {
            if (!ui.IsKeyDown(hotkeyVk)) ignoreNextPress = false;
            return;
        }
        if (hotkeyVk != 0 && !waitingForKey && ui.IsKeyPressed(hotkeyVk)) {
            showOsd = !showOsd;
            if (showOsd) {
                frameCounter = 0;
                QueryPerformanceCounter(&lastFrameQpc);
            }
            SaveConfig();
        }
    }

    [[nodiscard]] constexpr float GetPanelWidth() const noexcept {
        return compactMode ? 245.0f : 220.0f;
    }

    [[nodiscard]] constexpr float GetPanelHeight() const noexcept {
        return compactMode ? 58.0f : 102.0f;
    }

    void DrawOSD(ShawarmaUI::Context& ui) {
        if (!showOsd) return;

        const float screenW = static_cast<float>(std::max(320, ui.GetClientWidth()));
        const float screenH = static_cast<float>(std::max(240, ui.GetClientHeight()));
        const float maxW = std::max(12.0f, screenW - GetPanelWidth() - 12.0f);
        const float maxH = std::max(12.0f, screenH - GetPanelHeight() - 12.0f);

        if (posX < 0.0f) posX = maxW;
        posX = std::clamp(posX, 0.0f, maxW);
        posY = std::clamp(posY, 0.0f, maxH);

        ui.SetCursorPos(static_cast<int>(posX), static_cast<int>(posY));

        const uint8_t savedAlpha = ui.style.panelBg.a;
        const uint8_t savedBorderA = ui.style.border.a;
        ui.style.panelBg.a = static_cast<uint8_t>(std::clamp(bgAlpha, 0.0f, 0.9f) * 255.0f);
        if (bgAlpha <= 0.01f) ui.style.border.a = 0;

        {
            auto panel = ui.Panel("", {}, static_cast<int>(GetPanelWidth()));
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

        ui.style.panelBg.a = savedAlpha;
        ui.style.border.a = savedBorderA;
    }

    void DrawSettingsUI(ShawarmaUI::Context& ui, int& sharedLang) {
        const auto& tr = GetTexts(sharedLang);
        bool saveNeeded = false;

        if (ui.Button(tr.langBtn, -1, 24)) {
            sharedLang = (sharedLang == 0) ? 1 : 0;
            saveNeeded = true;
        }

        if (ui.ToggleSwitch(tr.showOsd, showOsd)) {
            saveNeeded = true;
            if (showOsd) { frameCounter = 0; QueryPerformanceCounter(&lastFrameQpc); }
        }
        saveNeeded |= ui.ToggleSwitch(tr.compactMode, compactMode);

        std::array<char, 40> buf{};
        std::snprintf(buf.data(), buf.size(), "%s: %.2f", tr.bgAlpha.data(), bgAlpha);
        saveNeeded |= ui.SliderFloat(bgAlpha, 0.0f, 0.9f, -1, 24, buf.data());

        const float screenW = static_cast<float>(std::max(320, ui.GetClientWidth()));
        const float screenH = static_cast<float>(std::max(240, ui.GetClientHeight()));
        const float rightMargin  = std::max(12.0f, screenW - GetPanelWidth() - 12.0f);
        const float bottomMargin = std::max(12.0f, screenH - GetPanelHeight() - 12.0f);

        if (posX < 0.0f) posX = rightMargin;

        std::snprintf(buf.data(), buf.size(), "%s: %.0f px", tr.posX.data(), posX);
        saveNeeded |= ui.SliderFloat(posX, 0.0f, rightMargin, -1, 24, buf.data());

        std::snprintf(buf.data(), buf.size(), "%s: %.0f px", tr.posY.data(), posY);
        saveNeeded |= ui.SliderFloat(posY, 0.0f, bottomMargin, -1, 24, buf.data());

        if (ui.Button(tr.topLeft, 85))  { posX = 12.0f;       posY = 12.0f;        saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.topRight, 85)) { posX = rightMargin; posY = 12.0f;        saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botLeft, 85))  { posX = 12.0f;       posY = bottomMargin; saveNeeded = true; }
        ui.SameLine();
        if (ui.Button(tr.botRight, 85)) { posX = rightMargin; posY = bottomMargin; saveNeeded = true; }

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

    LARGE_INTEGER qpcFreq{};
    LARGE_INTEGER lastFrameQpc{};
    uint32_t frameCounter = 0;
    float measuredFps = 0.0f;
    float measuredMs = 0.0f;

    bool initialized = false;
    bool showOsd = true;
    bool compactMode = false;
    float bgAlpha = 0.0f;
    float posX = -1.0f;
    float posY = 12.0f;
    unsigned int hotkeyVk = VK_F9;
    bool waitingForKey = false;
    bool ignoreNextPress = false;
    std::string apiName = "DXVK";
    std::wstring iniPath;

    static constexpr std::array<UiText, 2> kTexts{{
        { "Language: English", "Show On-Screen Monitor", "Compact Mode", "Background Opacity", "Horizontal Pos", "Vertical Pos",
          "Quick Corners:", "Top Left", "Top Right", "Bot Left", "Bot Right", "Toggle Hotkey:", "Press key...", "Reset" },
        { "Idioma: Portugues", "Mostrar Monitor na Tela", "Modo Compacto", "Opacidade Fundo", "Posicao Horizontal", "Posicao Vertical",
          "Cantos Rapidos:", "Sup. Esq", "Sup. Dir", "Inf. Esq", "Inf. Dir", "Tecla Atalho:", "Pressione...", "Padrao" }
    }};

    [[nodiscard]] static constexpr const UiText& GetTexts(int lang) noexcept {
        return kTexts.at(static_cast<size_t>(std::clamp(lang, 0, 1)));
    }

    void SensorWorkerLoop() {
        HMODULE hSysDxgi = nullptr;
        IDXGIAdapter3* adapter3 = nullptr;
        std::array<wchar_t, MAX_PATH> sysDir{};
        if (GetSystemDirectoryW(sysDir.data(), static_cast<DWORD>(sysDir.size())) > 0) {
            std::wstring sysDxgi(sysDir.data());
            sysDxgi.append(L"\\dxgi.dll");
            hSysDxgi = LoadLibraryW(sysDxgi.c_str());
            if (hSysDxgi != nullptr) {
                using PFN_CreateDXGIFactory1 = HRESULT(WINAPI*)(REFIID, void**);
                auto pCreateFactory = reinterpret_cast<PFN_CreateDXGIFactory1>(
                    GetProcAddress(hSysDxgi, "CreateDXGIFactory1"));
                IDXGIFactory4* factory = nullptr;
                if (pCreateFactory != nullptr && SUCCEEDED(pCreateFactory(__uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory)))) {
                    IDXGIAdapter1* ad1 = nullptr;
                    uint64_t maxVram = 0;
                    for (UINT i = 0; factory->EnumAdapters1(i, &ad1) != DXGI_ERROR_NOT_FOUND; ++i) {
                        DXGI_ADAPTER_DESC1 desc{};
                        ad1->GetDesc1(&desc);
                        if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
                            IDXGIAdapter3* tmp = nullptr;
                            if (SUCCEEDED(ad1->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&tmp)))) {
                                if (adapter3 == nullptr || desc.DedicatedVideoMemory > maxVram) {
                                    if (adapter3 != nullptr) adapter3->Release();
                                    adapter3 = tmp;
                                    maxVram = desc.DedicatedVideoMemory;
                                } else tmp->Release();
                            }
                        }
                        ad1->Release();
                    }
                    factory->Release();
                }
            }
        }

        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER counter = nullptr;
        if (PdhOpenQueryA(nullptr, 0, &query) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterA(query, "\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &counter) == ERROR_SUCCESS) {
                PdhCollectQueryData(query);
            } else { PdhCloseQuery(query); query = nullptr; }
        }

        ULONGLONG prevIdle = 0, prevKernel = 0, prevUser = 0;
        std::vector<char> pdhBuf(65536, 0);

        while (running.load(std::memory_order_acquire)) {
            if (showOsd) {
                FILETIME fi{}, fk{}, fu{};
                if (GetSystemTimes(&fi, &fk, &fu)) {
                    ULONGLONG idle = (static_cast<ULONGLONG>(fi.dwHighDateTime) << 32) | fi.dwLowDateTime;
                    ULONGLONG kern = (static_cast<ULONGLONG>(fk.dwHighDateTime) << 32) | fk.dwLowDateTime;
                    ULONGLONG user = (static_cast<ULONGLONG>(fu.dwHighDateTime) << 32) | fu.dwLowDateTime;
                    ULONGLONG sysDiff = (kern - prevKernel) + (user - prevUser);
                    if (sysDiff > 0 && prevKernel > 0) {
                        cpuUsage.store(std::clamp(100.0f * (1.0f - (static_cast<float>(idle - prevIdle) / sysDiff)), 0.0f, 100.0f), std::memory_order_relaxed);
                    }
                    prevIdle = idle; prevKernel = kern; prevUser = user;
                }
                if (query != nullptr && PdhCollectQueryData(query) == ERROR_SUCCESS) {
                    DWORD sz = static_cast<DWORD>(pdhBuf.size()), count = 0;
                    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_A*>(pdhBuf.data());
                    if (PdhGetFormattedCounterArrayA(counter, PDH_FMT_DOUBLE, &sz, &count, items) == ERROR_SUCCESS) {
                        double maxGpu = 0.0;
                        for (DWORD i = 0; i < count; ++i) {
                            const auto& it = *(items + i);
                            if (it.FmtValue.CStatus == ERROR_SUCCESS && it.FmtValue.doubleValue > maxGpu) maxGpu = it.FmtValue.doubleValue;
                        }
                        gpuUsage.store(std::clamp(static_cast<float>(maxGpu), 0.0f, 100.0f), std::memory_order_relaxed);
                    }
                }
                MEMORYSTATUSEX mem{}; mem.dwLength = sizeof(mem);
                if (GlobalMemoryStatusEx(&mem)) ramSysMb.store((mem.ullTotalPhys - mem.ullAvailPhys) >> 20, std::memory_order_relaxed);
                PROCESS_MEMORY_COUNTERS pmc{};
                if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) ramProcMb.store(pmc.WorkingSetSize >> 20, std::memory_order_relaxed);
                if (adapter3 != nullptr) {
                    DXGI_QUERY_VIDEO_MEMORY_INFO vi{};
                    if (SUCCEEDED(adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi))) vramMb.store(vi.CurrentUsage >> 20, std::memory_order_relaxed);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }

        if (query != nullptr) PdhCloseQuery(query);
        if (adapter3 != nullptr) adapter3->Release();
        if (hSysDxgi != nullptr) FreeLibrary(hSysDxgi);
    }

    void EnsureIniPath() {
        if (!iniPath.empty()) return;
        std::array<wchar_t, MAX_PATH> exe{};
        DWORD len = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
        if (len > 0 && len < exe.size()) {
            std::wstring_view sv(exe.data(), len);
            size_t slash = sv.find_last_of(L"\\/");
            if (slash != std::wstring_view::npos) { iniPath.assign(sv.substr(0, slash + 1)); iniPath.append(L"WorickBSuite.ini"); }
        }
    }

    void SaveConfig() {
        EnsureIniPath();
        if (iniPath.empty()) return;
        std::array<wchar_t, 32> bA{}, bX{}, bY{};
        std::swprintf(bA.data(), bA.size(), L"%.2f", bgAlpha);
        std::swprintf(bX.data(), bX.size(), L"%.0f", posX);
        std::swprintf(bY.data(), bY.size(), L"%.0f", posY);
        WritePrivateProfileStringW(L"Monitor", L"ShowOSD", showOsd ? L"1" : L"0", iniPath.c_str());
        WritePrivateProfileStringW(L"Monitor", L"Compact", compactMode ? L"1" : L"0", iniPath.c_str());
        WritePrivateProfileStringW(L"Monitor", L"BgAlpha", bA.data(), iniPath.c_str());
        WritePrivateProfileStringW(L"Monitor", L"PosX", bX.data(), iniPath.c_str());
        WritePrivateProfileStringW(L"Monitor", L"PosY", bY.data(), iniPath.c_str());
    }

    void LoadConfig() {
        EnsureIniPath();
        if (iniPath.empty()) return;
        showOsd = GetPrivateProfileIntW(L"Monitor", L"ShowOSD", 1, iniPath.c_str()) != 0;
        compactMode = GetPrivateProfileIntW(L"Monitor", L"Compact", 0, iniPath.c_str()) != 0;
        std::array<wchar_t, 32> bA{}, bX{}, bY{};
        GetPrivateProfileStringW(L"Monitor", L"BgAlpha", L"0.00", bA.data(), static_cast<DWORD>(bA.size()), iniPath.c_str());
        GetPrivateProfileStringW(L"Monitor", L"PosX", L"-1", bX.data(), static_cast<DWORD>(bX.size()), iniPath.c_str());
        GetPrivateProfileStringW(L"Monitor", L"PosY", L"12", bY.data(), static_cast<DWORD>(bY.size()), iniPath.c_str());
        bgAlpha = std::clamp(std::wcstof(bA.data(), nullptr), 0.0f, 0.9f);
        posX = std::wcstof(bX.data(), nullptr);
        posY = std::max(0.0f, std::wcstof(bY.data(), nullptr));
    }
};

} // namespace WorickB
