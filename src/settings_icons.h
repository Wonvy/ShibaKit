#pragma once
#include <windows.h>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace settings_web {

std::vector<BYTE> encodeIconPng(HICON icon, int targetSize = 32);

class IconStore {
public:
  void put(const std::wstring &key, std::vector<BYTE> png);
  std::optional<std::vector<BYTE>> get(std::wstring_view key) const;
  bool contains(std::wstring_view key) const;
  void clearPrefix(std::wstring_view prefix);
  void clear();

  bool registerIcon(const std::wstring &key, HICON icon, int size = 32);
  bool registerResourceIcon(const std::wstring &key, HINSTANCE instance, UINT resourceId, int size = 48);
  bool registerFileIcon(const std::wstring &key, const std::wstring &path, int size = 32);
  bool registerLocationIcon(const std::wstring &key, const std::wstring &iconSpec,
                            const std::wstring &fallbackPath = {}, int size = 32);

private:
  mutable std::mutex mutex_;
  std::map<std::wstring, std::vector<BYTE>, std::less<>> items_;
};

} // namespace settings_web
