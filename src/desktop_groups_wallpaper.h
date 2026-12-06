#pragma once
#include "desktop_groups_model.h"
#include <windows.h>
#include <shobjidl.h>
#include <memory>
#include <vector>

namespace desktop_groups {
struct WallpaperFrame {
  RECT screen{};
  int width = 0, height = 0;
  std::vector<DWORD> pixels; // Opaque BGRA, reduced-resolution desktop wallpaper.
};
struct WallpaperPlacement { double left, top, width, height; };
struct BackdropTransform {
  double width = 0, height = 0;
  double scaleX = 1, scaleY = 1;
  double translateX = 0, translateY = 0;
  bool valid = false;
};
WallpaperPlacement placeWallpaper(SIZE image, RECT screen, DESKTOP_WALLPAPER_POSITION position);
BackdropTransform computeBackdropTransform(RECT wallpaperScreen, SIZE wallpaperPixels,
                                           RECT boxScreen, double rasterizationScale) noexcept;
void blurWallpaper(WallpaperFrame &frame, int radius);
int wallpaperBlurRadius(const WallpaperFrame &frame, int strength);
bool isSolidColorWallpaper(std::wstring_view spiWallpaperPath, DWORD backgroundType) noexcept;
// UI-thread cache. File decoding/blur happens on a worker; movement never reads files.
std::shared_ptr<const WallpaperFrame> wallpaperBackdrop(int strength = defaultBlurStrength);
void invalidateWallpaperBackdrop();
}
