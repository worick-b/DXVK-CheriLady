#include "worickb_sensors.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <pdh.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace WorickB {

struct SystemSensors::Impl {
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
    ULONGLONG prevIdle = 0;
    ULONGLONG prevKernel = 0;
    ULONGLONG prevUser = 0;
    std::vector<uint8_t> rawBuf;

    Impl() {
        if (PdhOpenQueryA(nullptr, 0, &query) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterA(query, "\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &counter) == ERROR_SUCCESS) {
                PdhCollectQueryData(query);
            } else {
                PdhCloseQuery(query);
                query = nullptr;
            }
        }
    }

    ~Impl() {
        if (query != nullptr) PdhCloseQuery(query);
    }
};

SystemSensors::SystemSensors() : pImpl(new Impl()) {}
SystemSensors::~SystemSensors() { delete pImpl; }

SensorSnapshot SystemSensors::Poll() {
    SensorSnapshot snap{};
    if (pImpl == nullptr) return snap;

    FILETIME fi{}, fk{}, fu{};
    if (GetSystemTimes(&fi, &fk, &fu)) {
        const ULONGLONG idle = (static_cast<ULONGLONG>(fi.dwHighDateTime) << 32) | fi.dwLowDateTime;
        const ULONGLONG kern = (static_cast<ULONGLONG>(fk.dwHighDateTime) << 32) | fk.dwLowDateTime;
        const ULONGLONG user = (static_cast<ULONGLONG>(fu.dwHighDateTime) << 32) | fu.dwLowDateTime;
        const ULONGLONG sysDiff = (kern - pImpl->prevKernel) + (user - pImpl->prevUser);
        if (sysDiff > 0 && pImpl->prevKernel > 0) {
            const float idleRatio = static_cast<float>(idle - pImpl->prevIdle) / static_cast<float>(sysDiff);
            snap.cpuUsage = std::clamp(100.0f * (1.0f - idleRatio), 0.0f, 100.0f);
        }
        pImpl->prevIdle = idle;
        pImpl->prevKernel = kern;
        pImpl->prevUser = user;
    }

    if (pImpl->query != nullptr && PdhCollectQueryData(pImpl->query) == ERROR_SUCCESS) {
        DWORD sz = 0;
        DWORD count = 0;
        PdhGetFormattedCounterArrayA(pImpl->counter, PDH_FMT_DOUBLE, &sz, &count, nullptr);
        if (sz > 0 && count > 0) {
            pImpl->rawBuf.resize(static_cast<size_t>(sz));
            auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_A*>(pImpl->rawBuf.data());
            if (PdhGetFormattedCounterArrayA(pImpl->counter, PDH_FMT_DOUBLE, &sz, &count, items) == ERROR_SUCCESS) {
                double maxGpu = 0.0;
                for (DWORD i = 0; i < count; ++i) {
                    const auto& it = *(items + i);
                    if (it.FmtValue.CStatus == ERROR_SUCCESS && it.FmtValue.doubleValue > maxGpu) {
                        maxGpu = it.FmtValue.doubleValue;
                    }
                }
                snap.gpuUsage = std::clamp(static_cast<float>(maxGpu), 0.0f, 100.0f);
            }
        }
    }

    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) snap.ramSysMb = (mem.ullTotalPhys - mem.ullAvailPhys) >> 20;

    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) snap.ramProcMb = pmc.WorkingSetSize >> 20;

    return snap;
}

} // namespace WorickB
