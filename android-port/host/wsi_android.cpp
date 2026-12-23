// DXVK's window system layer for Android: a window handle is the place where the app keeps its ANativeWindow (which changes when
// the app comes back to the front); one monitor, always full screen.
#define VK_USE_PLATFORM_ANDROID_KHR 1
#include <android/native_window.h>
#include "wsi/wsi_platform.h"
#include "wsi/wsi_monitor.h"
#include "wsi/wsi_edid.h"
#include <vulkan/vulkan_android.h>
#include <atomic>
#include <cstring>
#include <utility>

namespace dxvk::wsi {
  // the display, as the activity reports it
  std::atomic<uint32_t> g_androidWidth { 1920 }, g_androidHeight { 1080 }, g_androidRefresh { 60 };

  std::optional<WsiDisplayMetadata> parseColorimetryInfo(const WsiEdidData&) { return std::nullopt; }

  class AndroidWsiDriver final : public WsiDriver {
    static constexpr uint32_t Sizes[][2] = { { 640, 480 }, { 800, 600 }, { 960, 540 }, { 1280, 720 }, { 1600, 900 }, { 1920, 1080 } };
    static HMONITOR monitor() { return reinterpret_cast<HMONITOR>(intptr_t(1)); }
    static bool fill(uint32_t w, uint32_t h, WsiMode* m) {
      m->width = w; m->height = h; m->refreshRate = WsiRational { g_androidRefresh.load() * 1000, 1000 }; m->bitsPerPixel = 32; m->interlaced = false;
      return true;
    }
  public:
    std::vector<const char*> getInstanceExtensions() override { return { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME }; }
    HMONITOR getDefaultMonitor() override { return monitor(); }
    HMONITOR enumMonitors(uint32_t index) override { return index == 0 ? monitor() : nullptr; }
    HMONITOR enumMonitors(const LUID**, uint32_t, uint32_t index) override { return enumMonitors(index); }
    bool getDisplayName(HMONITOR, WCHAR (&name)[32]) override {
      const char text[] = "\\\\.\\DISPLAY1"; std::memset(name, 0, sizeof(name));
      for (size_t i = 0; i < sizeof(text); i++) name[i] = WCHAR(text[i]);
      return true;
    }
    bool getDesktopCoordinates(HMONITOR, RECT* r) override { *r = RECT { 0, 0, LONG(g_androidWidth.load()), LONG(g_androidHeight.load()) }; return true; }
    bool getDisplayMode(HMONITOR m, uint32_t index, WsiMode* mode) override {
      uint32_t n = 0;
      for (auto& s : Sizes)
        if (s[0] < g_androidWidth && s[1] <= g_androidHeight && n++ == index) return fill(s[0], s[1], mode);
      return n == index && getCurrentDisplayMode(m, mode);
    }
    bool getCurrentDisplayMode(HMONITOR, WsiMode* m) override { return fill(g_androidWidth, g_androidHeight, m); }
    bool getDesktopDisplayMode(HMONITOR, WsiMode* m) override { return fill(g_androidWidth, g_androidHeight, m); }
    WsiEdidData getMonitorEdid(HMONITOR) override { return { }; }
    void getWindowSize(HWND w, uint32_t* width, uint32_t* height) override {
      auto* window = w ? *reinterpret_cast<ANativeWindow**>(w) : nullptr;
      if (width) *width = window ? uint32_t(ANativeWindow_getWidth(window)) : g_androidWidth.load();
      if (height) *height = window ? uint32_t(ANativeWindow_getHeight(window)) : g_androidHeight.load();
      if (width && height && *height > *width) std::swap(*width, *height);  // (the picture lies on an upright screen: dxvk_presenter.cpp)
    }
    void resizeWindow(HWND, DxvkWindowState*, uint32_t, uint32_t) override { }
    void saveWindowState(HWND, DxvkWindowState*, bool) override { }
    void restoreWindowState(HWND, DxvkWindowState*, bool) override { }
    bool setWindowMode(HMONITOR, HWND, DxvkWindowState*, const WsiMode&) override { return true; }
    bool enterFullscreenMode(HMONITOR, HWND, DxvkWindowState*, bool) override { return true; }
    bool leaveFullscreenMode(HWND, DxvkWindowState*) override { return true; }
    bool restoreDisplayMode() override { return true; }
    HMONITOR getWindowMonitor(HWND) override { return monitor(); }
    bool isWindow(HWND w) override { return w != nullptr; }
    bool isMinimized(HWND) override { return false; }
    bool isOccluded(HWND) override { return false; }
    void updateFullscreenWindow(HMONITOR, HWND, bool) override { }
    VkResult createSurface(HWND w, PFN_vkGetInstanceProcAddr get, VkInstance instance, VkSurfaceKHR* surface) override {
      auto create = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(get(instance, "vkCreateAndroidSurfaceKHR"));
      if (!create) return VK_ERROR_EXTENSION_NOT_PRESENT;
      VkAndroidSurfaceCreateInfoKHR info = { VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR };
      info.window = *reinterpret_cast<ANativeWindow**>(w);
      if (!info.window) return VK_ERROR_SURFACE_LOST_KHR;
      return create(instance, &info, nullptr, surface);
    }
  };

  static bool createAndroidWsiDriver(WsiDriver** driver) { *driver = new AndroidWsiDriver(); return true; }
  WsiBootstrap AndroidWSI = { "Android", createAndroidWsiDriver };
}
