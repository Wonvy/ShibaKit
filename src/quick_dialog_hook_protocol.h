#pragma once
#include <windows.h>
#include <cstdint>
#include <string>

namespace quick::dialog::hook {
inline constexpr wchar_t messageName[] = L"ShibaKit.DialogNavigate.v1";
inline constexpr char exportName[] = "ShibaKitDialogHookProc";
inline constexpr uint32_t magic = 0x534B444Eu; // 'SKDN'
inline constexpr uint32_t version = 1;
inline constexpr size_t maxPathChars = 32767;

enum class Method : uint32_t {
  None = 0,
  FileDialogSetFolder = 1,
  ShellBrowserBrowseObject = 2,
};

struct Payload {
  uint32_t magic;
  uint32_t version;
  uint64_t targetHwnd;
  uint32_t targetPid;
  uint32_t targetThread;
  volatile LONG handled;
  volatile LONG done;
  int32_t hr;
  uint32_t method;
  uint32_t pathLength;
  wchar_t path[maxPathChars + 1];
};

inline std::wstring mappingName(DWORD callerPid, uint32_t token) {
  return L"Local\\ShibaKit.DialogNav." + std::to_wstring(callerPid) + L"." + std::to_wstring(token);
}
}
