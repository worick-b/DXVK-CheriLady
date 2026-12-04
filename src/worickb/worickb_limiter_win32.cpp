#include "worickb_limiter.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <timeapi.h>
#include <immintrin.h>

namespace WorickB {

struct FPSLimiter::PlatformState {
    HANDLE timer = nullptr;
    LARGE_INTEGER qpcFreq{};
    LARGE_INTEGER lastFrameQpc{};
};

void FPSLimiter::Init() noexcept {
    if (initialized) return;
    initialized = true;
    platform = new PlatformState();
    QueryPerformanceFrequency(&platform->qpcFreq);
    QueryPerformanceCounter(&platform->lastFrameQpc);
    timeBeginPeriod(1);

    platform->timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (platform->timer == nullptr) {
        platform->timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
}

void FPSLimiter::Shutdown() noexcept {
    if (!initialized) return;
    if (platform != nullptr) {
        if (platform->timer != nullptr) CloseHandle(platform->timer);
        delete platform;
        platform = nullptr;
    }
    timeEndPeriod(1);
    initialized = false;
}

void FPSLimiter::Tick(void* nativeWindowHandle) noexcept {
    if (!enabled) {
        firstFrame = true;
        return;
    }
    if (platform == nullptr || platform->qpcFreq.QuadPart <= 0) return;

    LARGE_INTEGER nowQpc{};
    QueryPerformanceCounter(&nowQpc);

    if (firstFrame) {
        platform->lastFrameQpc = nowQpc;
        firstFrame = false;
        return;
    }

    HWND gameHwnd = static_cast<HWND>(nativeWindowHandle);
    bool isFocused = true;
    if (gameHwnd != nullptr) {
        HWND fg = GetForegroundWindow();
        if (fg != gameHwnd) isFocused = (GetAncestor(fg, GA_ROOTOWNER) == gameHwnd);
    }

    const float currentLimit = std::max(10.0f, isFocused ? fpsLimit : fpsLimitBg);
    const LONGLONG targetDelta = static_cast<LONGLONG>(static_cast<double>(platform->qpcFreq.QuadPart) / static_cast<double>(currentLimit));
    const LONGLONG targetQpc = platform->lastFrameQpc.QuadPart + targetDelta;

    if ((nowQpc.QuadPart - platform->lastFrameQpc.QuadPart) > (targetDelta * 3)) {
        platform->lastFrameQpc = nowQpc;
        return;
    }

    const LONGLONG ticksLeft = targetQpc - nowQpc.QuadPart;
    const LONGLONG threshold = (platform->qpcFreq.QuadPart * 15) / 10000;
    if (platform->timer != nullptr && ticksLeft > threshold) {
        const LONGLONG margin = (platform->qpcFreq.QuadPart * 5) / 10000;
        LARGE_INTEGER dueTime{};
        dueTime.QuadPart = -(((ticksLeft - margin) * 10000000LL) / platform->qpcFreq.QuadPart);
        SetWaitableTimer(platform->timer, &dueTime, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(platform->timer, INFINITE);
    }
    while (true) {
        QueryPerformanceCounter(&nowQpc);
        if (nowQpc.QuadPart >= targetQpc) break;
        _mm_pause();
    }
    QueryPerformanceCounter(&platform->lastFrameQpc);
}

std::string FPSLimiter::ResolveKeyName(unsigned int vk) {
    if (vk == 0x2C) return "Print Screen";
    UINT sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    if (vk >= 0x21 && vk <= 0x2E) sc |= 0x100;
    std::array<char, 32> buf{};
    if (GetKeyNameTextA(static_cast<LONG>(sc << 16), buf.data(), static_cast<int>(buf.size())) > 0) {
        return std::string(buf.data());
    }
    return "Key";
}

} // namespace WorickB

