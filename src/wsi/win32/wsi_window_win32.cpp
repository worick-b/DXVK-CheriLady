#include "wsi_platform_win32.h"

#include "../../util/util_string.h"
#include "../../util/util_gdi.h"
#include "../../util/log/log.h"
#include "../../worickb/worickb_engine.h"

namespace dxvk::wsi {

  static bool getMonitorDisplayMode(
          HMONITOR                hMonitor,
          DWORD                   modeNum,
          DEVMODEW*               pMode) {
    ::MONITORINFOEXW monInfo;
    monInfo.cbSize = sizeof(monInfo);

    if (!::GetMonitorInfoW(hMonitor, reinterpret_cast<MONITORINFO*>(&monInfo))) {
      Logger::err("Failed to query monitor info");
      return false;
    }

    return ::EnumDisplaySettingsW(monInfo.szDevice, modeNum, pMode);
  }


  void Win32WsiDriver::getWindowSize(
        HWND      hWindow,
        uint32_t* pWidth,
        uint32_t* pHeight) {
    RECT rect = { };
    ::GetClientRect(hWindow, &rect);

    if (pWidth)
      *pWidth = rect.right - rect.left;

    if (pHeight)
      *pHeight = rect.bottom - rect.top;
  }


  void Win32WsiDriver::resizeWindow(
          HWND             hWindow,
          DxvkWindowState* pState,
          uint32_t         width,
          uint32_t         height) {
    RECT newRect = { 0, 0, 0, 0 };
    RECT oldRect = { 0, 0, 0, 0 };

    ::GetWindowRect(hWindow, &oldRect);
    ::SetRect(&newRect, 0, 0, width, height);
    ::AdjustWindowRectEx(&newRect,
      ::GetWindowLongW(hWindow, GWL_STYLE), FALSE,
      ::GetWindowLongW(hWindow, GWL_EXSTYLE));
    ::SetRect(&newRect, 0, 0, newRect.right - newRect.left, newRect.bottom - newRect.top);
    ::OffsetRect(&newRect, oldRect.left, oldRect.top);
    ::MoveWindow(hWindow, newRect.left, newRect.top,
        newRect.right - newRect.left, newRect.bottom - newRect.top, TRUE);
  }


  void Win32WsiDriver::saveWindowState(
          HWND             hWindow,
          DxvkWindowState* pState,
          bool             saveStyle) {
    if (saveStyle) {
      LONG style   = ::GetWindowLongW(hWindow, GWL_STYLE);
      LONG exstyle = ::GetWindowLongW(hWindow, GWL_EXSTYLE);

      pState->win.style = style;
      pState->win.exstyle = exstyle;
    }

    ::GetWindowRect(hWindow, &pState->win.rect);
  }


  void Win32WsiDriver::restoreWindowState(
          HWND             hWindow,
          DxvkWindowState* pState,
          bool             restoreCoordinates) {
    UINT flags = SWP_FRAMECHANGED | SWP_NOACTIVATE;
    const RECT rect = pState->win.rect;

    if (!restoreCoordinates)
      flags |= SWP_NOSIZE | SWP_NOMOVE;

    ::SetWindowPos(hWindow, (pState->win.exstyle & WS_EX_TOPMOST) ? HWND_TOPMOST : HWND_NOTOPMOST,
      rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, flags);
  }


  bool Win32WsiDriver::setWindowMode(
          HMONITOR                hMonitor,
          HWND                    hWindow,
          DxvkWindowState*        pState,
    const WsiMode&                mode) {
    DEVMODEW devMode = { };
    devMode.dmSize = sizeof(devMode);

    if (!getMonitorDisplayMode(hMonitor, ENUM_CURRENT_SETTINGS, &devMode))
      return false;

    uint32_t targetW = mode.width  ? mode.width  : devMode.dmPelsWidth;
    uint32_t targetH = mode.height ? mode.height : devMode.dmPelsHeight;

    // Se a resolucao pedida for igual ou maior que a tela, ajusta bordas para borderless
    if (targetW >= devMode.dmPelsWidth && targetH >= devMode.dmPelsHeight) {
      RECT bounds = { };
      getDesktopCoordinates(hMonitor, &bounds);
      ::SetWindowPos(hWindow, HWND_TOP,
        bounds.left, bounds.top,
        bounds.right - bounds.left, bounds.bottom - bounds.top,
        SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    } else {
      resizeWindow(hWindow, pState, targetW, targetH);
    }

    return true;
  }


  bool Win32WsiDriver::enterFullscreenMode(
          HMONITOR         hMonitor,
          HWND             hWindow,
          DxvkWindowState* pState,
          [[maybe_unused]]
          bool             modeSwitch) {
    RECT rect = { };
    getDesktopCoordinates(hMonitor, &rect);

    ::GetWindowRect(hWindow, &pState->win.rect);

    LONG style   = ::GetWindowLongW(hWindow, GWL_STYLE);
    LONG exstyle = ::GetWindowLongW(hWindow, GWL_EXSTYLE);

    style   &= ~WS_OVERLAPPEDWINDOW;
    style   |= WS_POPUP;
    exstyle &= ~(WS_EX_OVERLAPPEDWINDOW | WS_EX_TOPMOST);

    ::SetWindowLongW(hWindow, GWL_STYLE, style);
    ::SetWindowLongW(hWindow, GWL_EXSTYLE, exstyle);

    ::SetWindowPos(hWindow, HWND_TOP,
      rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
      SWP_FRAMECHANGED | SWP_SHOWWINDOW);

    m_lastForegroundTimestamp = 0;
    return true;
  }


  bool Win32WsiDriver::leaveFullscreenMode(
          HWND             hWindow,
          DxvkWindowState* pState) {
    LONG curStyle   = ::GetWindowLongW(hWindow, GWL_STYLE)   & ~(WS_VISIBLE | WS_POPUP);
    LONG curExstyle = ::GetWindowLongW(hWindow, GWL_EXSTYLE) & ~WS_EX_TOPMOST;

    if (curStyle   == (pState->win.style   & ~(WS_VISIBLE    | WS_OVERLAPPEDWINDOW | WS_POPUP))
     && curExstyle == (pState->win.exstyle & ~(WS_EX_TOPMOST | WS_EX_OVERLAPPEDWINDOW))) {
      ::SetWindowLongW(hWindow, GWL_STYLE,   pState->win.style);
      ::SetWindowLongW(hWindow, GWL_EXSTYLE, pState->win.exstyle);
    }

    return true;
  }


  bool Win32WsiDriver::restoreDisplayMode() {
    return true;
  }


  HMONITOR Win32WsiDriver::getWindowMonitor(HWND hWindow) {
    RECT windowRect = { 0, 0, 0, 0 };
    ::GetWindowRect(hWindow, &windowRect);

    return ::MonitorFromPoint(
      { (windowRect.left + windowRect.right) / 2,
        (windowRect.top + windowRect.bottom) / 2 },
      MONITOR_DEFAULTTOPRIMARY);
  }


  bool Win32WsiDriver::isWindow(HWND hWindow) {
    return ::IsWindow(hWindow);
  }


  bool Win32WsiDriver::isMinimized(HWND hWindow) {
    return (::GetWindowLongW(hWindow, GWL_STYLE) & WS_MINIMIZE) != 0;
  }


  bool Win32WsiDriver::isOccluded(HWND hWindow) {
    if (::GetForegroundWindow() == hWindow) {
      m_lastForegroundTimestamp = GetTickCount64();
      return false;
    }
    return m_lastForegroundTimestamp && GetTickCount64() - m_lastForegroundTimestamp > 100;
  }


  void Win32WsiDriver::updateFullscreenWindow(
          HMONITOR hMonitor,
          HWND     hWindow,
          bool     forceTopmost) {
    RECT bounds = { };
    wsi::getDesktopCoordinates(hMonitor, &bounds);

    ::SetWindowPos(hWindow, HWND_TOP,
      bounds.left, bounds.top,
      bounds.right - bounds.left, bounds.bottom - bounds.top,
      SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
  }


  VkResult Win32WsiDriver::createSurface(
          HWND                hWindow,
          PFN_vkGetInstanceProcAddr pfnVkGetInstanceProcAddr,
          VkInstance          instance,
          VkSurfaceKHR*       pSurface) {
    if (hWindow != nullptr)
      WorickB::Engine::Instance().AttachWindow(hWindow);

    HINSTANCE hInstance = reinterpret_cast<HINSTANCE>(
      GetWindowLongPtr(hWindow, GWLP_HINSTANCE));

    auto pfnVkCreateWin32SurfaceKHR = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(
      pfnVkGetInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR"));

    if (!pfnVkCreateWin32SurfaceKHR)
      return VK_ERROR_FEATURE_NOT_PRESENT;

    VkWin32SurfaceCreateInfoKHR info = { VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
    info.hinstance  = hInstance;
    info.hwnd       = hWindow;

    return (*pfnVkCreateWin32SurfaceKHR)(instance, &info, nullptr, pSurface);
  }

}
