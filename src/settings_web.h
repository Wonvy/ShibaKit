#pragma once
#include "navigation.h"
#include <optional>

namespace settings_web {
std::optional<int> tryRun(HINSTANCE instance, navigation::SettingsPage initialPage);
}
