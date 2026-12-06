#include "quick_dialog_hook_protocol.h"
#include <oleacc.h>
#include <shlguid.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <algorithm>
#include <cwchar>
#include <string>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
namespace proto = quick::dialog::hook;

constexpr UINT cwmGetIShellBrowser = WM_USER + 7;

bool classIs(HWND window, const wchar_t *name) {
  wchar_t cls[128]{};
  return window && GetClassNameW(window, cls, ARRAYSIZE(cls)) && !wcscmp(cls, name);
}

bool isShellBrowserHostClass(HWND window) {
  wchar_t cls[128]{};
  if (!window || !GetClassNameW(window, cls, ARRAYSIZE(cls))) return false;
  return !wcscmp(cls, L"#32770") || !wcscmp(cls, L"DUIViewWndClassName") ||
         !wcscmp(cls, L"CtrlNotifySink") || !wcscmp(cls, L"ExplorerBrowser") ||
         !wcscmp(cls, L"SHELLDLL_DefView") || !wcscmp(cls, L"CabinetWClass") ||
         !wcscmp(cls, L"ExploreWClass");
}

HWND findShellDefView(HWND dialog) {
  HWND found = nullptr;
  EnumChildWindows(dialog, [](HWND child, LPARAM data) -> BOOL {
    if (classIs(child, L"SHELLDLL_DefView")) {
      *reinterpret_cast<HWND *>(data) = child;
      return FALSE;
    }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&found));
  return found;
}

bool isReadableMemory(const void *address, size_t bytes) noexcept {
  if (!address || !bytes) return false;
  const auto addr = reinterpret_cast<uintptr_t>(address);
  if (addr < 0x10000u || (addr & (sizeof(void *) - 1)) != 0) return false;
  MEMORY_BASIC_INFORMATION info{};
  if (!VirtualQuery(address, &info, sizeof(info))) return false;
  if (info.State != MEM_COMMIT) return false;
  const DWORD protect = info.Protect & 0xffu;
  if (protect == PAGE_NOACCESS || (info.Protect & PAGE_GUARD)) return false;
  const bool readable = protect == PAGE_READONLY || protect == PAGE_READWRITE ||
                        protect == PAGE_WRITECOPY || protect == PAGE_EXECUTE_READ ||
                        protect == PAGE_EXECUTE_READWRITE || protect == PAGE_EXECUTE_WRITECOPY;
  if (!readable) return false;
  const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
  return addr + bytes <= regionEnd;
}

// Validates a raw LRESULT from CWM_GETISHELLBROWSER under SEH without C++ unwinding.
// On success returns an AddRef'd IShellBrowser* via QueryInterface.
bool probeShellBrowserPointer(LRESULT raw, IShellBrowser **out) noexcept {
  if (!out) return false;
  *out = nullptr;
  if (raw <= 0) return false;
  const auto *candidate = reinterpret_cast<const void *>(static_cast<uintptr_t>(raw));
  if (!isReadableMemory(candidate, sizeof(void *))) return false;
  __try {
    const void *vtable = *reinterpret_cast<const void *const *>(candidate);
    if (!isReadableMemory(vtable, sizeof(void *) * 3)) return false;
    const void *qi = *reinterpret_cast<const void *const *>(vtable);
    if (!qi) return false;
    auto *unknown = reinterpret_cast<IUnknown *>(static_cast<uintptr_t>(raw));
    IShellBrowser *browser = nullptr;
    if (SUCCEEDED(unknown->QueryInterface(IID_IShellBrowser, reinterpret_cast<void **>(&browser))) && browser) {
      *out = browser;
      return true;
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    *out = nullptr;
  }
  return false;
}

ComPtr<IShellBrowser> queryBrowserFromAccessible(HWND window, DWORD objectId) {
  using AccFn = HRESULT (STDAPICALLTYPE *)(HWND, DWORD, REFIID, void **);
  static const AccFn accFromWindow = []() -> AccFn {
    HMODULE mod = GetModuleHandleW(L"oleacc.dll");
    if (!mod) mod = LoadLibraryW(L"oleacc.dll");
    return mod ? reinterpret_cast<AccFn>(GetProcAddress(mod, "AccessibleObjectFromWindow")) : nullptr;
  }();
  if (!accFromWindow || !window) return {};
  ComPtr<IAccessible> accessible;
  if (FAILED(accFromWindow(window, objectId, IID_PPV_ARGS(&accessible))) || !accessible) return {};
  ComPtr<IServiceProvider> services;
  if (FAILED(accessible.As(&services)) || !services) return {};
  ComPtr<IShellBrowser> browser;
  for (const GUID &sid : {SID_STopLevelBrowser, SID_SInPlaceBrowser, IID_IShellBrowser, IID_ICommDlgBrowser}) {
    if (SUCCEEDED(services->QueryService(sid, IID_PPV_ARGS(&browser))) && browser) return browser;
  }
  return {};
}

ComPtr<IShellBrowser> findShellBrowser(HWND dialog, HWND defView) {
  std::vector<HWND> candidates;
  const auto pushUnique = [&](HWND h) {
    if (h && std::find(candidates.begin(), candidates.end(), h) == candidates.end()) candidates.push_back(h);
  };
  pushUnique(dialog);
  for (HWND current = defView; current; current = GetParent(current)) {
    pushUnique(current);
    if (current == dialog) break;
  }

  // Strategy 1: CWM_GETISHELLBROWSER (WM_USER + 7) on verified Shell/ComDlg frames.
  for (HWND candidate : candidates) {
    if (!isShellBrowserHostClass(candidate)) continue;
    const LRESULT raw = SendMessageW(candidate, cwmGetIShellBrowser, 0, 0);
    ComPtr<IShellBrowser> browser;
    if (probeShellBrowserPointer(raw, &browser) && browser) return browser;
  }

  // Strategy 2: In-process IAccessible -> IServiceProvider -> IShellBrowser.
  std::vector<HWND> accTargets;
  if (defView) {
    accTargets.push_back(defView);
    if (const HWND viewChild = GetWindow(defView, GW_CHILD)) accTargets.push_back(viewChild);
  }
  accTargets.push_back(dialog);
  for (HWND target : accTargets) {
    if (auto browser = queryBrowserFromAccessible(target, static_cast<DWORD>(OBJID_CLIENT))) return browser;
    if (auto browser = queryBrowserFromAccessible(target, static_cast<DWORD>(OBJID_WINDOW))) return browser;
  }
  return {};
}

ComPtr<IFileDialog> findFileDialog(IShellBrowser *browser) {
  if (!browser) return {};
  ComPtr<IFileDialog> fileDialog;
  if (SUCCEEDED(browser->QueryInterface(IID_PPV_ARGS(&fileDialog))) && fileDialog) return fileDialog;
  ComPtr<IServiceProvider> services;
  if (SUCCEEDED(browser->QueryInterface(IID_PPV_ARGS(&services))) && services) {
    if (SUCCEEDED(services->QueryService(IID_ICommDlgBrowser, IID_PPV_ARGS(&fileDialog))) && fileDialog)
      return fileDialog;
    if (SUCCEEDED(services->QueryService(IID_IFileDialog, IID_PPV_ARGS(&fileDialog))) && fileDialog)
      return fileDialog;
  }
  return {};
}

HRESULT navigateDialogInProcess(HWND dialog, const std::wstring &path, uint32_t &method) {
  method = static_cast<uint32_t>(proto::Method::None);
  const HWND defView = findShellDefView(dialog);
  if (!defView) return E_NOINTERFACE;

  ComPtr<IShellBrowser> browser = findShellBrowser(dialog, defView);
  if (!browser) return E_NOINTERFACE;

  ComPtr<IShellItem> folder;
  HRESULT hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&folder));
  if (FAILED(hr) || !folder) return FAILED(hr) ? hr : E_FAIL;

  SFGAOF attrs = 0;
  if (FAILED(folder->GetAttributes(SFGAO_FOLDER, &attrs)) || !(attrs & SFGAO_FOLDER)) {
    return HRESULT_FROM_WIN32(ERROR_DIRECTORY);
  }

  if (ComPtr<IFileDialog> fileDialog = findFileDialog(browser.Get())) {
    hr = fileDialog->SetFolder(folder.Get());
    if (SUCCEEDED(hr)) {
      method = static_cast<uint32_t>(proto::Method::FileDialogSetFolder);
      return S_OK;
    }
  }

  PIDLIST_ABSOLUTE pidl = nullptr;
  hr = SHGetIDListFromObject(folder.Get(), &pidl);
  if (FAILED(hr) || !pidl) {
    hr = SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr);
  }
  if (FAILED(hr) || !pidl) return FAILED(hr) ? hr : E_FAIL;

  hr = browser->BrowseObject(pidl, SBSP_SAMEBROWSER | SBSP_ABSOLUTE);
  CoTaskMemFree(pidl);
  if (SUCCEEDED(hr)) {
    method = static_cast<uint32_t>(proto::Method::ShellBrowserBrowseObject);
    return S_OK;
  }
  return hr;
}

void handleNavigateMessage(MSG *msg) noexcept {
  msg->message = WM_NULL;
  const DWORD callerPid = static_cast<DWORD>(msg->wParam);
  const uint32_t token = static_cast<uint32_t>(msg->lParam);
  if (!callerPid || !token) return;

  try {
    const auto name = proto::mappingName(callerPid, token);
    HANDLE mapping = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name.c_str());
    if (!mapping) return;
    struct CloseGuard { HANDLE h; ~CloseGuard() { if (h) CloseHandle(h); } } closeGuard{mapping};

    auto *payload = static_cast<proto::Payload *>(
        MapViewOfFile(mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(proto::Payload)));
    if (!payload) return;
    struct UnmapGuard { void *p; ~UnmapGuard() { if (p) UnmapViewOfFile(p); } } unmapGuard{payload};

    if (payload->magic != proto::magic || payload->version != proto::version) return;
    if (payload->targetPid != GetCurrentProcessId() || payload->targetThread != GetCurrentThreadId()) return;
    const HWND target = reinterpret_cast<HWND>(static_cast<UINT_PTR>(payload->targetHwnd));
    if (!target || !IsWindow(target)) return;
    if (msg->hwnd && msg->hwnd != target && !IsChild(target, msg->hwnd)) return;
    if (!payload->pathLength || payload->pathLength > proto::maxPathChars) return;
    if (InterlockedExchange(&payload->handled, 1) != 0) return;

    std::wstring path(payload->path, payload->pathLength);
    if (path.find(L'\0') != std::wstring::npos) {
      payload->hr = static_cast<int32_t>(E_INVALIDARG);
      MemoryBarrier();
      InterlockedExchange(&payload->done, 1);
      return;
    }

    uint32_t method = 0;
    HRESULT hr = E_FAIL;
    try {
      hr = navigateDialogInProcess(target, path, method);
    } catch (...) {
      hr = E_FAIL;
    }
    payload->method = method;
    payload->hr = static_cast<int32_t>(hr);
    MemoryBarrier();
    InterlockedExchange(&payload->done, 1);
  } catch (...) {}
}
} // namespace

extern "C" LRESULT CALLBACK ShibaKitDialogHookProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code == HC_ACTION && wParam == PM_REMOVE && lParam) {
    static const UINT navMsg = RegisterWindowMessageW(proto::messageName);
    auto *msg = reinterpret_cast<MSG *>(lParam);
    if (navMsg && msg->message == navMsg) {
      handleNavigateMessage(msg);
    }
  }
  return CallNextHookEx(nullptr, code, wParam, lParam);
}
