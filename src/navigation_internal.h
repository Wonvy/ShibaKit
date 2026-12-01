#pragma once
#include "desktop_groups.h"
#include "navigation.h"
#include "quick_find_settings.h"
#include <array>
#include <optional>
#include <string>

namespace navigation {
struct CoreSettingsState {
  bool notes = false;
  std::array<bool, 3> noteHidden{false, false, false};
  Action action = Action::Parent;
  Action preferred = Action::Parent;
  bool quick = false;
  bool dialogs = false;
  bool elevatedDialogs = false;
  bool desktopGroups = false;
  desktop_groups::Appearance boxStyle{};
  quick_find::Settings quickFind{};
  bool tabs = false;
  bool preferNewTab = false;
  bool tabsSupported = false;
  ui::ThemeMode theme = ui::ThemeMode::System;
  bool automaticUpdate = false;
  bool updateConfigured = false;
};

CoreSettingsState readCoreSettings();
void applyCoreSettings(bool notes, Action action, Action preferred, bool quick, bool dialogs,
                       ui::ThemeMode theme, bool tabs, bool preferNewTab,
                       std::optional<desktop_groups::Appearance> boxStyleOverride = std::nullopt,
                       std::optional<bool> desktopGroupsEnabled = std::nullopt);
void refreshLanguageMenus();
bool automaticUpdatesEnabled();
void setAutomaticUpdatesEnabled(bool enabled);
bool automaticCheckDue();
bool claimAutomaticCheck();
bool modernInstallation();
bool canInstallAutomatically();
quick_find::Settings toggleQuickFindMaster(bool wantEnabled);
void copyTextToClipboard(HWND owner, const std::wstring &text);
UINT selectPageMessage();
} // namespace navigation
