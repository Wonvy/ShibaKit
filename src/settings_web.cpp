#include "settings_web.h"
#include "app_version.h"
#include "core.h"
#include "desktop_groups.h"
#include "language.h"
#include "navigation_internal.h"
#include "resource.h"
#include "settings_bridge.h"
#include "settings_icons.h"
#include "settings_json.h"
#include "theme.h"
#include "window_position.h"
#include <windows.h>
#include <objbase.h>
#include <unknwn.h>
#include <EventToken.h>
#include <wrl/client.h>
#include <WebView2.h>
#pragma warning(push, 3)
#include <WebView2EnvironmentOptions.h>
#pragma warning(pop)
#include <dwmapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace settings_web {
namespace {
using Microsoft::WRL::ComPtr;

constexpr wchar_t webWindowClass[] = L"ShibaKit.Settings.Web";
constexpr wchar_t originPrefix[] = L"https://shibakit.local/";
constexpr UINT_PTR showFallbackTimer = 101;
constexpr UINT msgRunRpc = WM_APP + 120;
constexpr UINT msgEmitEvent = WM_APP + 121;
constexpr UINT msgCloseWindow = WM_APP + 122;
constexpr UINT msgInitWebView = WM_APP + 123;

std::filesystem::path shibakitDataRoot() {
  try {
    return fn::localRoot();
  } catch (...) {
    std::error_code ec;
    auto tmp = std::filesystem::temp_directory_path(ec);
    return (ec || tmp.empty()) ? std::filesystem::path(L".") : (tmp / L"ShibaKit");
  }
}

bool probeDirectoryWritable(const std::filesystem::path &dir) {
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  if (ec) return false;
  const auto probe = dir / L".write_probe";
  const HANDLE handle = CreateFileW(probe.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  CloseHandle(handle);
  return true;
}

std::mutex &logMutex() {
  static std::mutex m;
  return m;
}

void writeTrace(std::string_view line, bool truncate = false) {
  try {
    std::lock_guard lock(logMutex());
    const auto mode = truncate ? (std::ios::binary | std::ios::trunc) : (std::ios::binary | std::ios::app);
    std::error_code ec;
    const auto primary = shibakitDataRoot() / L"Logs" / L"settings_web.log";
    std::filesystem::create_directories(primary.parent_path(), ec);
    std::ofstream out(primary, mode);
    if (!out) {
      const auto fallback = std::filesystem::temp_directory_path(ec) / L"ShibaKit-settings_web.log";
      out.open(fallback, mode);
    }
    if (out) {
      out.write(line.data(), static_cast<std::streamsize>(line.size()));
      out.put('\n');
    }
  } catch (...) {}
}

std::string toUtf8(std::wstring_view text) {
  if (text.empty()) return {};
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                        nullptr, 0, nullptr, nullptr);
  if (bytes <= 0) return {};
  std::string out(static_cast<size_t>(bytes), '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                      out.data(), bytes, nullptr, nullptr);
  return out;
}

std::string hexHr(HRESULT hr) {
  char buf[24]{};
  sprintf_s(buf, "0x%08lX", static_cast<unsigned long>(hr));
  return buf;
}

bool isWin11MicaSupported() {
  using RtlGetVersionFn = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
  static const bool supported = [] {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return false;
    auto rtlGetVersion = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (!rtlGetVersion) return false;
    RTL_OSVERSIONINFOW info{sizeof(info)};
    if (rtlGetVersion(&info) != 0) return false;
    return info.dwMajorVersion > 10 || (info.dwMajorVersion == 10 && info.dwBuildNumber >= 22621);
  }();
  return supported;
}

std::pair<const BYTE *, DWORD> loadRcDataRaw(HINSTANCE instance, UINT resourceId) {
  HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
  if (!res) return {nullptr, 0};
  HGLOBAL mem = LoadResource(instance, res);
  if (!mem) return {nullptr, 0};
  const DWORD bytes = SizeofResource(instance, res);
  const void *ptr = LockResource(mem);
  return {static_cast<const BYTE *>(ptr), bytes};
}

ComPtr<IStream> streamFromBytes(const void *data, ULONG size) {
  if (!data || !size) return nullptr;
  HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, size);
  if (!hGlobal) return nullptr;
  void *dest = GlobalLock(hGlobal);
  if (!dest) {
    GlobalFree(hGlobal);
    return nullptr;
  }
  memcpy(dest, data, size);
  GlobalUnlock(hGlobal);
  ComPtr<IStream> stream;
  if (FAILED(CreateStreamOnHGlobal(hGlobal, TRUE, &stream))) {
    GlobalFree(hGlobal);
    return nullptr;
  }
  return stream;
}

std::wstring userDataFolder() {
  const auto primary = shibakitDataRoot() / L"WebView2";
  if (probeDirectoryWritable(primary / L"EBWebView")) return primary.native();
  std::error_code ec;
  const auto fallback = std::filesystem::temp_directory_path(ec) / L"ShibaKit-WebView2";
  probeDirectoryWritable(fallback / L"EBWebView");
  return fallback.native();
}

bool envFlagEnabled(const wchar_t *name) {
  wchar_t buf[8]{};
  const DWORD len = GetEnvironmentVariableW(name, buf, ARRAYSIZE(buf));
  return len > 0 && std::wstring_view(buf) == L"1";
}

template <typename Interface, typename Fn, typename... Args>
class ComHandler final : public Interface {
public:
  explicit ComHandler(Fn fn) : fn_(std::move(fn)) {}
  ~ComHandler() = default;

  STDMETHODIMP QueryInterface(REFIID riid, void **ppv) override {
    if (!ppv) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(Interface)) {
      *ppv = static_cast<Interface *>(this);
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++refCount_; }
  STDMETHODIMP_(ULONG) Release() override {
    const ULONG count = --refCount_;
    if (count == 0) delete this;
    return count;
  }

  STDMETHODIMP Invoke(Args... args) override {
    return fn_(args...);
  }

private:
  std::atomic<ULONG> refCount_{1};
  Fn fn_;
};

template <typename Interface, typename Fn, typename... Args>
ComPtr<Interface> makeHandlerImpl(HRESULT (STDMETHODCALLTYPE Interface::*)(Args...), Fn fn) {
  ComPtr<Interface> ptr;
  ptr.Attach(new ComHandler<Interface, Fn, Args...>(std::move(fn)));
  return ptr;
}

template <typename Interface, typename Fn>
ComPtr<Interface> makeHandler(Fn fn) {
  return makeHandlerImpl<Interface>(&Interface::Invoke, std::move(fn));
}

struct WebSettingsHost {
  HINSTANCE instance = nullptr;
  HWND hwnd = nullptr;
  navigation::SettingsPage initialPage = navigation::SettingsPage::Features;
  IconStore icons;
  std::unique_ptr<Bridge> bridge;
  ComPtr<ICoreWebView2Environment> environment;
  ComPtr<ICoreWebView2Controller> controller;
  ComPtr<ICoreWebView2> webview;
  EventRegistrationToken webResourceToken{};
  EventRegistrationToken messageToken{};
  EventRegistrationToken navStartingToken{};
  EventRegistrationToken newWindowToken{};

  ui::Theme theme;
  UINT dpi = 96;
  bool micaRequested = false;
  bool micaActive = false;
  bool shown = false;
  bool initFailed = false;
  bool automaticChecked = false;

  int scale(int logical) const { return MulDiv(logical, dpi, 96); }

  void applyDwmAndBackground() {
    if (!hwnd) return;
    theme.reset(ui::configuredTheme());
    const auto &pal = theme.colors;
    BOOL dark = pal.dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark)))) {
      DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
    }
    const DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));

    micaActive = false;
    if (micaRequested && !pal.highContrast) {
      const DWORD tabbed = 4; // DWMSBT_TABBEDWINDOW (Mica Alt)
      const DWORD mainMica = 2; // DWMSBT_MAINWINDOW
      if (SUCCEEDED(DwmSetWindowAttribute(hwnd, 38, &tabbed, sizeof(tabbed))) ||
          SUCCEEDED(DwmSetWindowAttribute(hwnd, 38, &mainMica, sizeof(mainMica)))) {
        const MARGINS margins{-1, -1, -1, -1};
        if (SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd, &margins))) {
          micaActive = true;
        }
      }
    }
    if (!micaActive) {
      const DWORD none = 1; // DWMSBT_NONE
      DwmSetWindowAttribute(hwnd, 38, &none, sizeof(none));
      const MARGINS zero{0, 0, 0, 0};
      DwmExtendFrameIntoClientArea(hwnd, &zero);
    }

    ComPtr<ICoreWebView2Controller2> controller2;
    if (controller && SUCCEEDED(controller.As(&controller2)) && controller2) {
      COREWEBVIEW2_COLOR color{};
      if (micaActive) {
        color = {0, 0, 0, 0};
      } else {
        color = {255, GetRValue(pal.background), GetGValue(pal.background), GetBValue(pal.background)};
      }
      controller2->put_DefaultBackgroundColor(color);
    }
    InvalidateRect(hwnd, nullptr, TRUE);
  }

  void resizeWebView() {
    if (!controller || !hwnd) return;
    RECT bounds{};
    GetClientRect(hwnd, &bounds);
    controller->put_Bounds(bounds);
  }

  void revealWindow() {
    if (shown || !hwnd || initFailed) return;
    shown = true;
    KillTimer(hwnd, showFallbackTimer);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    if (!automaticChecked && bridge) {
      automaticChecked = true;
      bridge->startAutomaticUpdateIfDue();
    }
  }

  void postJson(const json::Value &value) {
    if (!webview) return;
    const auto text = json::stringify(value);
    webview->PostWebMessageAsJson(text.c_str());
  }

  void emitEvent(const std::wstring &eventName, const json::Value &payload) {
    json::Object envelope;
    envelope[L"type"] = L"event";
    envelope[L"event"] = eventName;
    envelope[L"payload"] = payload;
    postJson(std::move(envelope));
  }

  void handleRpcPayload(const std::wstring &raw) {
    if (!bridge) return;
    json::Value request;
    try {
      request = json::parse(raw);
    } catch (...) {
      return;
    }
    if (!request.isObject()) return;

    if (request.str(L"type") == L"ui.ready") {
      writeTrace("ui.ready");
      revealWindow();
      return;
    }

    const auto *idVal = request.find(L"id");
    const std::wstring method = request.str(L"method");
    const json::Value params = request.find(L"params") ? *request.find(L"params") : json::Object{};
    if (method.empty()) return;

    json::Object reply;
    reply[L"type"] = L"response";
    if (idVal) reply[L"id"] = *idVal;
    try {
      reply[L"ok"] = true;
      reply[L"result"] = bridge->handle(method, params, initialPage);
      if (hwnd && (method == L"prefs.setLanguage" || method == L"prefs.importLanguage")) {
        SetWindowTextW(hwnd, lang::text(L"ShibaKit 系统工具设置"));
      }
    } catch (const fn::Error &e) {
      reply[L"ok"] = false;
      reply[L"error"] = e.message;
    } catch (const std::exception &) {
      reply[L"ok"] = false;
      reply[L"error"] = std::wstring(lang::text(L"操作未完成，请稍后重试。"));
    } catch (...) {
      reply[L"ok"] = false;
      reply[L"error"] = std::wstring(lang::text(L"操作未完成，请稍后重试。"));
    }
    postJson(std::move(reply));
  }

  void handleWebResource(ICoreWebView2WebResourceRequestedEventArgs *args) {
    if (!args || !environment) return;
    ComPtr<ICoreWebView2WebResourceRequest> request;
    if (FAILED(args->get_Request(&request)) || !request) return;
    PWSTR rawUri = nullptr;
    if (FAILED(request->get_Uri(&rawUri)) || !rawUri) return;
    std::wstring uri(rawUri);
    CoTaskMemFree(rawUri);

    if (!uri.starts_with(originPrefix)) return;
    std::wstring path = uri.substr(std::wstring_view(originPrefix).size());
    std::wstring query;
    if (const auto q = path.find(L'?'); q != std::wstring::npos) {
      query = path.substr(q + 1);
      path.resize(q);
    }

    auto respond = [&](const void *data, ULONG size, const wchar_t *mime, int status = 200,
                       const wchar_t *reason = L"OK") {
      auto stream = streamFromBytes(data, size);
      ComPtr<ICoreWebView2WebResourceResponse> response;
      const std::wstring headers = std::wstring(L"Content-Type: ") + mime + L"\r\nCache-Control: no-store";
      if (SUCCEEDED(environment->CreateWebResourceResponse(stream.Get(), status, reason, headers.c_str(), &response)) &&
          response) {
        args->put_Response(response.Get());
      }
    };

    if (path.empty() || path == L"index.html") {
      auto [ptr, len] = loadRcDataRaw(instance, IDR_SETTINGS_HTML);
      writeTrace("webResource index.html bytes=" + std::to_string(len));
      respond(ptr, len, L"text/html; charset=utf-8");
      return;
    }
    if (path == L"styles.css") {
      auto [ptr, len] = loadRcDataRaw(instance, IDR_SETTINGS_CSS);
      respond(ptr, len, L"text/css; charset=utf-8");
      return;
    }
    if (path == L"app.js") {
      auto [ptr, len] = loadRcDataRaw(instance, IDR_SETTINGS_JS);
      respond(ptr, len, L"application/javascript; charset=utf-8");
      return;
    }
    if (path == L"app-icon.png") {
      if (!icons.contains(L"app")) icons.registerResourceIcon(L"app", instance, IDI_SHIBAKIT, 48);
      if (auto png = icons.get(L"app")) {
        respond(png->data(), static_cast<ULONG>(png->size()), L"image/png");
      } else {
        respond("not found", 9, L"text/plain", 404, L"Not Found");
      }
      return;
    }
    if (path == L"icon") {
      std::wstring key;
      if (query.starts_with(L"k=")) key = query.substr(2);
      if (auto png = icons.get(key)) {
        respond(png->data(), static_cast<ULONG>(png->size()), L"image/png");
      } else {
        respond("not found", 9, L"text/plain", 404, L"Not Found");
      }
      return;
    }
    respond("not found", 9, L"text/plain", 404, L"Not Found");
  }

  void attachWebView(ICoreWebView2Controller *ctrl) {
    controller = ctrl;
    if (!controller || FAILED(controller->get_CoreWebView2(&webview)) || !webview) {
      initFailed = true;
      if (!shown && hwnd) DestroyWindow(hwnd);
      return;
    }

    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(webview->get_Settings(&settings)) && settings) {
      settings->put_IsScriptEnabled(TRUE);
      settings->put_IsWebMessageEnabled(TRUE);
      settings->put_AreDefaultScriptDialogsEnabled(FALSE);
      settings->put_AreDefaultContextMenusEnabled(FALSE);
      settings->put_IsStatusBarEnabled(FALSE);
      settings->put_IsZoomControlEnabled(FALSE);
      settings->put_IsBuiltInErrorPageEnabled(FALSE);
#ifdef _DEBUG
      const BOOL devTools = TRUE;
#else
      const BOOL devTools = envFlagEnabled(L"SHIBAKIT_WEB_DEVTOOLS") ? TRUE : FALSE;
#endif
      settings->put_AreDevToolsEnabled(devTools);

      ComPtr<ICoreWebView2Settings3> settings3;
      if (SUCCEEDED(settings.As(&settings3)) && settings3) {
        settings3->put_AreBrowserAcceleratorKeysEnabled(devTools);
      }
    }

    applyDwmAndBackground();
    resizeWebView();
    controller->put_IsVisible(TRUE);

    webview->AddWebResourceRequestedFilter(L"https://shibakit.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

    webview->add_WebResourceRequested(
        makeHandler<ICoreWebView2WebResourceRequestedEventHandler>(
            [this](ICoreWebView2 *, ICoreWebView2WebResourceRequestedEventArgs *args) -> HRESULT {
              handleWebResource(args);
              return S_OK;
            })
            .Get(),
        &webResourceToken);

    webview->add_WebMessageReceived(
        makeHandler<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *args) -> HRESULT {
              PWSTR raw = nullptr;
              if (args && SUCCEEDED(args->get_WebMessageAsJson(&raw)) && raw) {
                auto *payload = new std::wstring(raw);
                CoTaskMemFree(raw);
                if (!PostMessageW(hwnd, msgRunRpc, 0, reinterpret_cast<LPARAM>(payload))) {
                  delete payload;
                }
              }
              return S_OK;
            })
            .Get(),
        &messageToken);

    webview->add_NavigationStarting(
        makeHandler<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args) -> HRESULT {
              PWSTR raw = nullptr;
              if (args && SUCCEEDED(args->get_Uri(&raw)) && raw) {
                const bool allowed = std::wstring_view(raw).starts_with(originPrefix);
                CoTaskMemFree(raw);
                if (!allowed) args->put_Cancel(TRUE);
              }
              return S_OK;
            })
            .Get(),
        &navStartingToken);

    webview->add_NewWindowRequested(
        makeHandler<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *args) -> HRESULT {
              if (args) args->put_Handled(TRUE);
              return S_OK;
            })
            .Get(),
        &newWindowToken);

    webview->Navigate(L"https://shibakit.local/index.html");
  }

  void teardown() {
    if (webview) {
      webview->remove_WebResourceRequested(webResourceToken);
      webview->remove_WebMessageReceived(messageToken);
      webview->remove_NavigationStarting(navStartingToken);
      webview->remove_NewWindowRequested(newWindowToken);
      webview.Reset();
    }
    if (controller) {
      controller->Close();
      controller.Reset();
    }
    environment.Reset();
    bridge.reset();
    desktop_groups::restoreAppearance();
  }
};

LRESULT CALLBACK webWindowProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
  auto *state = reinterpret_cast<WebSettingsHost *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    state = static_cast<WebSettingsHost *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    state->hwnd = hwnd;
  }
  if (!state) return DefWindowProcW(hwnd, message, w, l);

  if (message == navigation::selectPageMessage()) {
    const auto requested = w <= static_cast<WPARAM>(navigation::SettingsPage::Notes)
        ? navigation::SettingsPage(w)
        : navigation::SettingsPage::Features;
    state->emitEvent(L"navigate", json::Object{{L"page", pageKey(requested)}});
    ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(hwnd);
    return 0;
  }

  if (message == ui::themeChangedMessage()) {
    state->applyDwmAndBackground();
    if (state->bridge) state->emitEvent(L"theme.changed", state->bridge->themePayload());
    return 0;
  }

  switch (message) {
  case WM_CREATE: {
    SetPropW(hwnd, app::settingsWindowTag, reinterpret_cast<HANDLE>(1));
    state->dpi = GetDpiForWindow(hwnd);
    state->micaRequested = isWin11MicaSupported();
    state->applyDwmAndBackground();
    state->icons.registerResourceIcon(L"app", state->instance, IDI_SHIBAKIT, 48);
    Host host;
    host.instance = state->instance;
    host.window = hwnd;
    host.icons = &state->icons;
    host.mica = state->micaActive;
    host.emit = [hwnd](const std::wstring &eventName, const json::Value &payload) {
      if (!IsWindow(hwnd)) return;
      auto *msg = new std::pair<std::wstring, json::Value>(eventName, payload);
      if (!PostMessageW(hwnd, msgEmitEvent, 0, reinterpret_cast<LPARAM>(msg))) {
        delete msg;
      }
    };
    host.onThemeChanged = [state](ui::ThemeMode) {
      state->applyDwmAndBackground();
      if (state->bridge) state->emitEvent(L"theme.changed", state->bridge->themePayload());
    };
    host.onClose = [hwnd]() {
      if (IsWindow(hwnd)) PostMessageW(hwnd, msgCloseWindow, 0, 0);
    };
    state->bridge = std::make_unique<Bridge>(std::move(host));
    SetTimer(hwnd, showFallbackTimer, 4000, nullptr);
    PostMessageW(hwnd, msgInitWebView, 0, 0);
    return 0;
  }

  case msgInitWebView: {
    const auto dataDir = userDataFolder();
    writeTrace("initWebView dataDir=" + toUtf8(dataDir));
    auto options = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    if (options) {
      options->put_Language(lang::settings().choice == lang::Choice::English ? L"en-US" : L"zh-CN");
      options->put_AdditionalBrowserArguments(L"--disable-features=msWebOOUI,msPdfOOUI,msSmartScreenProtection");
    }
    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, dataDir.c_str(), options.Get(),
        makeHandler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [state](HRESULT envResult, ICoreWebView2Environment *env) -> HRESULT {
              writeTrace("envCallback hr=" + hexHr(envResult));
              if (FAILED(envResult) || !env || !IsWindow(state->hwnd)) {
                state->initFailed = true;
                if (!state->shown && IsWindow(state->hwnd)) DestroyWindow(state->hwnd);
                return S_OK;
              }
              state->environment = env;
              const HRESULT ctrlCallHr = env->CreateCoreWebView2Controller(
                  state->hwnd,
                  makeHandler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                      [state](HRESULT ctrlResult, ICoreWebView2Controller *ctrl) -> HRESULT {
                        writeTrace("ctrlCallback hr=" + hexHr(ctrlResult));
                        if (FAILED(ctrlResult) || !ctrl || !IsWindow(state->hwnd)) {
                          state->initFailed = true;
                          if (!state->shown && IsWindow(state->hwnd)) DestroyWindow(state->hwnd);
                          return S_OK;
                        }
                        state->attachWebView(ctrl);
                        writeTrace("attachWebView ok");
                        return S_OK;
                      })
                      .Get());
              if (FAILED(ctrlCallHr)) {
                writeTrace("CreateCoreWebView2Controller call hr=" + hexHr(ctrlCallHr));
                state->initFailed = true;
                if (!state->shown && IsWindow(state->hwnd)) DestroyWindow(state->hwnd);
              }
              return S_OK;
            })
            .Get());
    if (FAILED(hr)) {
      writeTrace("CreateCoreWebView2EnvironmentWithOptions call hr=" + hexHr(hr));
      state->initFailed = true;
      if (!state->shown) DestroyWindow(hwnd);
    }
    return 0;
  }

  case WM_ERASEBKGND:
    return 1;

  case WM_PAINT: {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    if (state->micaActive) {
      FillRect(dc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    } else {
      FillRect(dc, &rc, state->theme.background);
    }
    EndPaint(hwnd, &paint);
    return 0;
  }

  case WM_SIZE:
    state->resizeWebView();
    return 0;

  case WM_GETMINMAXINFO: {
    auto *limits = reinterpret_cast<MINMAXINFO *>(l);
    limits->ptMinTrackSize = {state->scale(860), state->scale(520)};
    return 0;
  }

  case WM_DPICHANGED: {
    state->dpi = HIWORD(w);
    auto *rect = reinterpret_cast<RECT *>(l);
    SetWindowPos(hwnd, nullptr, rect->left, rect->top,
                 rect->right - rect->left, rect->bottom - rect->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    state->resizeWebView();
    return 0;
  }

  case WM_SETTINGCHANGE:
    if (l && _wcsicmp(reinterpret_cast<LPCWSTR>(l), L"ImmersiveColorSet") != 0) return 0;
    [[fallthrough]];
  case WM_THEMECHANGED:
    state->applyDwmAndBackground();
    if (state->bridge) state->emitEvent(L"theme.changed", state->bridge->themePayload());
    return 0;

  case WM_TIMER:
    if (w == showFallbackTimer) {
      KillTimer(hwnd, showFallbackTimer);
      writeTrace(std::string("fallbackTimer webview=") + (state->webview ? "1" : "0") +
                 " shown=" + (state->shown ? "1" : "0"));
      if (state->webview) {
        state->revealWindow();
      } else if (!state->shown) {
        state->initFailed = true;
        DestroyWindow(hwnd);
      }
      return 0;
    }
    break;

  case msgRunRpc: {
    std::unique_ptr<std::wstring> payload(reinterpret_cast<std::wstring *>(l));
    if (payload) state->handleRpcPayload(*payload);
    return 0;
  }

  case msgEmitEvent: {
    std::unique_ptr<std::pair<std::wstring, json::Value>> msg(
        reinterpret_cast<std::pair<std::wstring, json::Value> *>(l));
    if (msg) state->emitEvent(msg->first, msg->second);
    return 0;
  }

  case msgCloseWindow:
    DestroyWindow(hwnd);
    return 0;

  case WM_CLOSE:
    if (state->bridge && state->bridge->isInstallingUpdate()) return 0;
    DestroyWindow(hwnd);
    return 0;

  case WM_DESTROY:
    KillTimer(hwnd, showFallbackTimer);
    state->teardown();
    RemovePropW(hwnd, app::settingsWindowTag);
    PostQuitMessage(0);
    return 0;

  case WM_NCDESTROY:
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    break;
  }
  return DefWindowProcW(hwnd, message, w, l);
}

} // namespace

std::optional<int> tryRun(HINSTANCE instance, navigation::SettingsPage initialPage) {
  PWSTR runtimeVersion = nullptr;
  const HRESULT verHr = GetAvailableCoreWebView2BrowserVersionString(nullptr, &runtimeVersion);
  if (FAILED(verHr) || !runtimeVersion || !*runtimeVersion) {
    writeTrace("tryRun no runtime hr=" + hexHr(verHr), true);
    if (runtimeVersion) CoTaskMemFree(runtimeVersion);
    return std::nullopt;
  }
  writeTrace("tryRun version=" + toUtf8(runtimeVersion), true);
  CoTaskMemFree(runtimeVersion);

  WNDCLASSW cls{};
  cls.lpfnWndProc = webWindowProc;
  cls.hInstance = instance;
  cls.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_SHIBAKIT));
  cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  cls.lpszClassName = webWindowClass;
  RegisterClassW(&cls);

  WebSettingsHost host;
  host.instance = instance;
  host.initialPage = initialPage;
  host.dpi = GetDpiForSystem();

  const RECT work = ui::mouseWorkArea();
  HWND hwnd = CreateWindowExW(
      0, webWindowClass, lang::text(L"ShibaKit 系统工具设置"),
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
      work.left, work.top, host.scale(1060), host.scale(700),
      nullptr, nullptr, instance, &host);
  if (!hwnd) {
    writeTrace("CreateWindowExW failed");
    return std::nullopt;
  }

  ui::centerLogical(hwnd, work, 1060, 700);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  writeTrace(std::string("tryRun exit initFailed=") + (host.initFailed ? "1" : "0") +
             " shown=" + (host.shown ? "1" : "0"));
  if (host.initFailed && !host.shown) return std::nullopt;
  return 0;
}

} // namespace settings_web
