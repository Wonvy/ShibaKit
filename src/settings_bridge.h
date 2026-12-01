#pragma once
#include "navigation.h"
#include "settings_icons.h"
#include "settings_json.h"
#include "theme.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <string>

namespace settings_web {

std::wstring pageKey(navigation::SettingsPage page);
navigation::SettingsPage parsePageKey(std::wstring_view key);

struct Host {
  HINSTANCE instance = nullptr;
  HWND window = nullptr;
  IconStore *icons = nullptr;
  bool mica = false;
  std::function<void(const std::wstring &eventName, const json::Value &payload)> emit;
  std::function<void(ui::ThemeMode mode)> onThemeChanged;
  std::function<void()> onClose;
};

class Bridge {
public:
  explicit Bridge(Host host);
  ~Bridge();
  Bridge(const Bridge &) = delete;
  Bridge &operator=(const Bridge &) = delete;

  json::Value handle(const std::wstring &method, const json::Value &params,
                     navigation::SettingsPage initialPage = navigation::SettingsPage::Features);
  json::Value themePayload() const;
  json::Value languagePayload() const;
  bool isInstallingUpdate() const;
  void startAutomaticUpdateIfDue();

private:
  struct Impl;
  std::shared_ptr<Impl> impl_;
};

} // namespace settings_web
