#include "settings_bridge.h"
#include "app_version.h"
#include "context_commands.h"
#include "context_inventory.h"
#include "context_order.h"
#include "core.h"
#include "custom_explorer_entries.h"
#include "desktop_folder_links.h"
#include "desktop_groups.h"
#include "explorer_entries.h"
#include "language.h"
#include "navigation_internal.h"
#include "quick_find.h"
#include "quick_find_settings.h"
#include "quick_folders.h"
#include "removed_entries.h"
#include "resource.h"
#include "system_icon_picker.h"
#include "this_pc_view.h"
#include "update.h"
#include <commdlg.h>
#include <commoncontrols.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <thread>
#include <variant>
#include <vector>

namespace settings_web {
namespace {
using Microsoft::WRL::ComPtr;
using navigation::Action;
using navigation::SettingsPage;

std::wstring hashKey(std::wstring_view text) {
  unsigned long long hash = 14695981039346656037ULL;
  for (wchar_t ch : text) {
    hash ^= static_cast<unsigned long long>(ch);
    hash *= 1099511628211ULL;
  }
  wchar_t buf[20]{};
  swprintf_s(buf, L"%016llx", hash);
  return buf;
}

std::wstring colorRefHex(COLORREF color) {
  wchar_t buf[16]{};
  swprintf_s(buf, L"#%02X%02X%02X", GetRValue(color), GetGValue(color), GetBValue(color));
  return buf;
}

std::wstring readAccentHex(bool dark, bool highContrast, COLORREF fallback) {
  if (highContrast) return colorRefHex(fallback);
  DWORD abgr = 0, bytes = sizeof(abgr);
  if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor",
                   RRF_RT_REG_DWORD, nullptr, &abgr, &bytes) == ERROR_SUCCESS) {
    const BYTE r = static_cast<BYTE>(abgr & 0xFF);
    const BYTE g = static_cast<BYTE>((abgr >> 8) & 0xFF);
    const BYTE b = static_cast<BYTE>((abgr >> 16) & 0xFF);
    wchar_t buf[16]{};
    swprintf_s(buf, L"#%02X%02X%02X", r, g, b);
    return buf;
  }
  return dark ? L"#60CDFF" : L"#0067C0";
}

std::wstring themeModeKey(ui::ThemeMode mode) {
  switch (mode) {
  case ui::ThemeMode::Light: return L"light";
  case ui::ThemeMode::Dark: return L"dark";
  default: return L"system";
  }
}

ui::ThemeMode parseThemeMode(std::wstring_view mode) {
  if (mode == L"light") return ui::ThemeMode::Light;
  if (mode == L"dark") return ui::ThemeMode::Dark;
  if (mode == L"system") return ui::ThemeMode::System;
  throw fn::Error{lang::text(L"请选择有效的主题。")};
}

std::wstring actionKey(Action action) {
  switch (action) {
  case Action::Off: return L"off";
  case Action::Back: return L"back";
  default: return L"parent";
  }
}

Action parsePreferredAction(std::wstring_view value) {
  if (value == L"back") return Action::Back;
  if (value == L"parent") return Action::Parent;
  throw fn::Error{lang::text(L"请选择有效的双击操作。")};
}

std::wstring sceneKey(context::Scene scene) {
  switch (scene) {
  case context::Scene::File: return L"file";
  case context::Scene::Extension: return L"extension";
  case context::Scene::Folder: return L"folder";
  case context::Scene::FolderBackground: return L"folderBackground";
  case context::Scene::Drive: return L"drive";
  case context::Scene::Desktop: return L"desktop";
  case context::Scene::New: return L"new";
  case context::Scene::SendTo: return L"sendTo";
  case context::Scene::OpenWith: return L"openWith";
  }
  return L"file";
}

context::Scene parseSceneKey(std::wstring_view key) {
  if (key == L"file") return context::Scene::File;
  if (key == L"extension") return context::Scene::Extension;
  if (key == L"folder") return context::Scene::Folder;
  if (key == L"folderBackground") return context::Scene::FolderBackground;
  if (key == L"drive") return context::Scene::Drive;
  if (key == L"desktop") return context::Scene::Desktop;
  if (key == L"new") return context::Scene::New;
  if (key == L"sendTo") return context::Scene::SendTo;
  if (key == L"openWith") return context::Scene::OpenWith;
  return context::Scene::File;
}

std::wstring modeKey(context::Mode mode) {
  switch (mode) {
  case context::Mode::Program: return L"program";
  case context::Mode::Cmd: return L"cmd";
  case context::Mode::PowerShell: return L"powershell";
  case context::Mode::Url: return L"url";
  }
  return L"program";
}

context::Mode parseCommandMode(std::wstring_view key) {
  if (key == L"cmd") return context::Mode::Cmd;
  if (key == L"powershell") return context::Mode::PowerShell;
  if (key == L"url") return context::Mode::Url;
  return context::Mode::Program;
}

std::wstring surfaceKey(explorer_entries::Surface surface) {
  switch (surface) {
  case explorer_entries::Surface::ThisPc: return L"thisPc";
  case explorer_entries::Surface::Navigation: return L"navigation";
  case explorer_entries::Surface::Desktop: return L"desktop";
  }
  return L"thisPc";
}

explorer_entries::Surface parseSurfaceKey(std::wstring_view key) {
  if (key == L"navigation") return explorer_entries::Surface::Navigation;
  if (key == L"desktop") return explorer_entries::Surface::Desktop;
  return explorer_entries::Surface::ThisPc;
}

std::wstring normalizeExtension(std::wstring value) {
  while (!value.empty() && value.front() == L' ') value.erase(value.begin());
  while (!value.empty() && value.back() == L' ') value.pop_back();
  if (!value.empty() && value.front() != L'.') value.insert(value.begin(), L'.');
  for (auto &ch : value)
    if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch + L'a' - L'A');
  return value;
}

std::wstring folderDisplayName(const std::wstring &path) {
  std::filesystem::path p(path);
  auto name = p.filename().native();
  if (name.empty()) name = p.parent_path().filename().native();
  if (name.empty()) name = path;
  return name;
}

std::wstring initialsSearchKey(std::wstring_view name) {
  quick_find::Name parsed(name);
  std::wstring out;
  for (const auto &ch : parsed.compact) {
    if (ch.value <= 0xFFFF) out.push_back(static_cast<wchar_t>(ch.value));
    for (int shift = 0; shift < 28; shift += 7) {
      const char32_t letter = (ch.initials >> shift) & 0x7FU;
      if (!letter) break;
      out.push_back(static_cast<wchar_t>(letter));
    }
  }
  return out;
}

json::Value serializeQuickFind(const quick_find::Settings &s) {
  json::Object obj;
  obj[L"boxes"] = s.boxes;
  obj[L"lists"] = s.lists;
  obj[L"explorer"] = s.explorer;
  obj[L"dialogs"] = s.dialogs;
  obj[L"openFolders"] = s.openFolders;
  obj[L"openFiles"] = s.openFiles;
  obj[L"atPointer"] = s.atPointer;
  obj[L"showIcons"] = s.showIcons;
  obj[L"visibleRows"] = static_cast<std::int64_t>(s.visibleRows);
  obj[L"enabled"] = s.boxes || s.lists || s.explorer || s.dialogs;
  return obj;
}

json::Value serializeBoxStyle(const desktop_groups::Appearance &a) {
  json::Object obj;
  obj[L"glass"] = a.glass;
  obj[L"radius"] = static_cast<std::int64_t>(a.radius);
  obj[L"opacity"] = static_cast<std::int64_t>(a.opacity);
  obj[L"shadow"] = a.shadow;
  obj[L"shadowOpacity"] = static_cast<std::int64_t>(a.shadowOpacity);
  obj[L"shadowBlur"] = static_cast<std::int64_t>(a.shadowBlur);
  obj[L"shadowOffset"] = static_cast<std::int64_t>(a.shadowOffset);
  return obj;
}

json::Value serializeCoreSettings(const navigation::CoreSettingsState &s) {
  json::Object obj;
  obj[L"notes"] = s.notes;
  json::Array noteHidden;
  for (bool h : s.noteHidden) noteHidden.push_back(h);
  obj[L"noteHidden"] = std::move(noteHidden);
  obj[L"doubleClickEnabled"] = s.action != Action::Off;
  obj[L"doubleClickAction"] = actionKey(s.action);
  obj[L"doubleClickPreferred"] = actionKey(s.preferred);
  obj[L"quickFolders"] = s.quick;
  obj[L"quickDialogs"] = s.dialogs;
  obj[L"elevatedDialogs"] = s.elevatedDialogs;
  obj[L"desktopGroups"] = s.desktopGroups;
  obj[L"boxStyle"] = serializeBoxStyle(s.boxStyle);
  obj[L"quickFind"] = serializeQuickFind(s.quickFind);
  obj[L"tabs"] = s.tabs;
  obj[L"preferNewTab"] = s.preferNewTab;
  obj[L"tabsSupported"] = s.tabsSupported;
  obj[L"theme"] = themeModeKey(s.theme);
  obj[L"automaticUpdate"] = s.automaticUpdate;
  obj[L"updateConfigured"] = s.updateConfigured;
  return obj;
}

std::wstring pickFolderDialog(HWND owner, const wchar_t *title, const std::wstring &initial = {}) {
  ComPtr<IFileOpenDialog> dialog;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
  FILEOPENDIALOGOPTIONS flags{};
  if (SUCCEEDED(hr)) hr = dialog->GetOptions(&flags);
  if (SUCCEEDED(hr)) hr = dialog->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
  if (SUCCEEDED(hr) && title) hr = dialog->SetTitle(title);
  if (SUCCEEDED(hr) && !initial.empty()) {
    ComPtr<IShellItem> start;
    if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr, IID_PPV_ARGS(&start))))
      dialog->SetFolder(start.Get());
  }
  if (FAILED(hr)) throw fn::Error{lang::text(L"无法打开文件夹选择窗口。")};
  hr = dialog->Show(owner);
  if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
  ComPtr<IShellItem> item;
  if (SUCCEEDED(hr)) hr = dialog->GetResult(&item);
  PWSTR raw = nullptr;
  if (SUCCEEDED(hr)) hr = item ? item->GetDisplayName(SIGDN_FILESYSPATH, &raw) : E_FAIL;
  std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
  if (FAILED(hr) || !path) throw fn::Error{lang::text(L"无法打开文件夹选择窗口。")};
  return path.get();
}

std::wstring pickProgramDialog(HWND owner, const std::wstring &initial = {}) {
  ComPtr<IFileOpenDialog> dialog;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
  FILEOPENDIALOGOPTIONS flags{};
  if (SUCCEEDED(hr)) hr = dialog->GetOptions(&flags);
  if (SUCCEEDED(hr)) hr = dialog->SetOptions(flags | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
  if (SUCCEEDED(hr)) {
    const COMDLG_FILTERSPEC filters[] = {
        {L"Programs", L"*.exe;*.bat;*.cmd;*.ps1;*.lnk;*.msc"},
        {L"All Files", L"*.*"},
    };
    dialog->SetFileTypes(ARRAYSIZE(filters), filters);
    dialog->SetTitle(lang::text(L"程序路径"));
  }
  if (SUCCEEDED(hr) && !initial.empty()) {
    std::filesystem::path initPath(initial);
    if (std::filesystem::exists(initPath)) {
      const auto dir = std::filesystem::is_directory(initPath) ? initPath : initPath.parent_path();
      ComPtr<IShellItem> start;
      if (SUCCEEDED(SHCreateItemFromParsingName(dir.c_str(), nullptr, IID_PPV_ARGS(&start))))
        dialog->SetFolder(start.Get());
    }
  }
  if (FAILED(hr)) throw fn::Error{lang::text(L"无法打开文件选择窗口。")};
  hr = dialog->Show(owner);
  if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
  ComPtr<IShellItem> item;
  if (SUCCEEDED(hr)) hr = dialog->GetResult(&item);
  PWSTR raw = nullptr;
  if (SUCCEEDED(hr)) hr = item ? item->GetDisplayName(SIGDN_FILESYSPATH, &raw) : E_FAIL;
  std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
  if (FAILED(hr) || !path) throw fn::Error{lang::text(L"无法打开文件选择窗口。")};
  return path.get();
}

std::wstring pickLanguageFileDialog(HWND owner, bool importing) {
  std::wstring path(32768, L'\0');
  if (!importing) wcscpy_s(path.data(), path.size(), L"ShibaKit-language.xml");
  OPENFILENAMEW dialog{sizeof(dialog)};
  dialog.hwndOwner = owner;
  dialog.lpstrFilter = L"XML (*.xml)\0*.xml\0\0";
  dialog.lpstrFile = path.data();
  dialog.nMaxFile = static_cast<DWORD>(path.size());
  dialog.lpstrDefExt = L"xml";
  dialog.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (importing ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
  if (!(importing ? GetOpenFileNameW(&dialog) : GetSaveFileNameW(&dialog))) {
    if (CommDlgExtendedError()) throw std::runtime_error("File picker failed");
    return {};
  }
  path.resize(wcslen(path.c_str()));
  return path;
}

std::vector<context::MenuPreviewItem> readActualOrder(context::Scene scene, const std::wstring &currentExtension,
                                                      const std::vector<std::wstring> &handlerCandidates,
                                                      const std::vector<std::wstring> &hiddenHandlers,
                                                      std::vector<context::MenuPreviewItem> &hiddenItems) {
  auto read = [&](const std::wstring &path, context::PreviewTarget target = context::PreviewTarget::Object) {
    return context::actualMenuOrder(nullptr, path, target, handlerCandidates, hiddenHandlers, &hiddenItems);
  };
  auto submenu = [](std::vector<context::MenuPreviewItem> items, std::wstring_view chinese, std::wstring_view english) {
    for (auto &item : items) {
      std::wstring_view caption = item.caption;
      if (caption.size() >= 3 && caption[caption.size() - 3] == L'(' && caption.back() == L')')
        caption.remove_suffix(3);
      if (!item.children.empty() && (caption == chinese || caption == english)) return std::move(item.children);
    }
    return std::vector<context::MenuPreviewItem>{};
  };
  if (scene == context::Scene::New)
    return submenu(context::actualMenuOrder(nullptr, L"", context::PreviewTarget::Background), L"新建", L"New");
  if (scene == context::Scene::Desktop)
    return read(L"", context::PreviewTarget::Background);
  std::error_code error;
  const auto temp = std::filesystem::temp_directory_path(error);
  if (error) return {};
  if (scene == context::Scene::Folder || scene == context::Scene::Drive || scene == context::Scene::FolderBackground)
    return read((scene == context::Scene::Drive ? temp.root_path() : temp).native(),
                scene == context::Scene::FolderBackground ? context::PreviewTarget::Background : context::PreviewTarget::Object);
  if (scene == context::Scene::File) {
    wchar_t system[MAX_PATH]{};
    const auto length = GetSystemDirectoryW(system, ARRAYSIZE(system));
    if (!length || length >= ARRAYSIZE(system)) return {};
    return read((std::filesystem::path(system) / L"notepad.exe").native());
  }
  const auto sampleExtension = scene == context::Scene::SendTo ? std::wstring(L".png") : currentExtension;
  if (sampleExtension.size() < 2 || sampleExtension.size() > 32 ||
      sampleExtension.substr(1).find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789_-") != std::wstring::npos)
    return {};
  GUID id{};
  if (FAILED(CoCreateGuid(&id))) return {};
  wchar_t name[40]{};
  if (!StringFromGUID2(id, name, ARRAYSIZE(name))) return {};
  const auto path = temp / (std::wstring(L"ShibaKit-") + name + sampleExtension);
  const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
      nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr);
  if (file == INVALID_HANDLE_VALUE) return {};
  CloseHandle(file);
  struct Sample { const std::filesystem::path &path; ~Sample() { DeleteFileW(path.c_str()); } } sample{path};
  auto items = read(path.native());
  if (scene == context::Scene::SendTo) return submenu(std::move(items), L"发送到", L"Send to");
  if (scene == context::Scene::OpenWith) return submenu(std::move(items), L"打开方式", L"Open with");
  return items;
}

DWORD openRegistryKeyInRegedit(std::wstring path) {
  wchar_t windows[MAX_PATH]{};
  const auto length = GetWindowsDirectoryW(windows, ARRAYSIZE(windows));
  if (!length || length >= ARRAYSIZE(windows)) return DWORD(ERROR_PATH_NOT_FOUND);
  const auto regedit = std::filesystem::path(windows) / L"regedit.exe";
  constexpr UINT computerCaption = 19;
  wchar_t root[256]{};
  if (auto resources = LoadLibraryExW(regedit.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE)) {
    LoadStringW(resources, computerCaption, root, ARRAYSIZE(root));
    FreeLibrary(resources);
  }
  if (!*root) return DWORD(ERROR_RESOURCE_NAME_NOT_FOUND);
  const auto lastKey = std::wstring(root) + L"\\" + path;
  constexpr auto key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit";
  const auto result = RegSetKeyValueW(HKEY_CURRENT_USER, key, L"LastKey", REG_SZ, root,
      static_cast<DWORD>((wcslen(root) + 1) * sizeof(wchar_t)));
  if (result != ERROR_SUCCESS) return static_cast<DWORD>(result);
  SHELLEXECUTEINFOW run{sizeof(run)};
  run.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS;
  run.lpFile = regedit.c_str();
  run.lpParameters = L"-m";
  run.nShow = SW_SHOWNORMAL;
  const auto apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  const DWORD error = ShellExecuteExW(&run) ? ERROR_SUCCESS : GetLastError();
  if (SUCCEEDED(apartment)) CoUninitialize();
  if (error != ERROR_SUCCESS) return error;
  if (!run.hProcess) return DWORD(ERROR_NOT_READY);
  struct Process { HANDLE handle; ~Process() { CloseHandle(handle); } } process{run.hProcess};
  if (WaitForInputIdle(process.handle, 5000) != 0) return DWORD(ERROR_TIMEOUT);
  struct Address { DWORD process; HWND field; } address{GetProcessId(process.handle), nullptr};
  EnumWindows([](HWND candidate, LPARAM data) -> BOOL {
    auto &address = *reinterpret_cast<Address *>(data);
    DWORD pid = 0;
    GetWindowThreadProcessId(candidate, &pid);
    if (pid == address.process && IsWindowVisible(candidate))
      address.field = FindWindowExW(candidate, nullptr, L"Edit", nullptr);
    return !address.field;
  }, reinterpret_cast<LPARAM>(&address));
  if (!address.field) return DWORD(ERROR_NOT_READY);
  DWORD_PTR accepted = 0;
  if (!SendMessageTimeoutW(address.field, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(lastKey.c_str()),
                          SMTO_ABORTIFHUNG | SMTO_BLOCK, 1500, &accepted) ||
      !accepted || !PostMessageW(address.field, WM_KEYDOWN, VK_RETURN, 1))
    return DWORD(ERROR_ACCESS_DENIED);
  return DWORD(ERROR_SUCCESS);
}

using EntryRow = std::variant<explorer_entries::Entry, desktop_folder_links::Entry,
                              explorer_entries::CustomEntry, this_pc_view::Item>;

template <class T> const std::wstring &entryIdentity(const T &entry) {
  if constexpr (std::is_same_v<T, desktop_folder_links::Entry>) return entry.path;
  else return entry.id;
}

template <class T> constexpr bool entryHasVisibility =
    std::is_same_v<T, explorer_entries::Entry> || std::is_same_v<T, desktop_folder_links::Entry>;

std::wstring entryUid(const EntryRow &row) {
  return std::visit([](const auto &entry) -> std::wstring {
    using T = std::decay_t<decltype(entry)>;
    std::wstring prefix;
    if constexpr (std::is_same_v<T, explorer_entries::Entry>) prefix = L"entry:";
    else if constexpr (std::is_same_v<T, desktop_folder_links::Entry>) prefix = L"link:";
    else if constexpr (std::is_same_v<T, explorer_entries::CustomEntry>) prefix = L"custom:";
    else prefix = L"native:";
    return prefix + entryIdentity(entry);
  }, row);
}

constexpr wchar_t settingsKey[] = L"Software\\ShibaKit";
constexpr wchar_t viewPreference[] = L"EntryIconView";

} // namespace

std::wstring pageKey(SettingsPage page) {
  switch (page) {
  case SettingsPage::Features: return L"features";
  case SettingsPage::Notes: return L"notes";
  case SettingsPage::DoubleClick: return L"doubleClick";
  case SettingsPage::QuickFolders: return L"quickFolders";
  case SettingsPage::BoxAppearance: return L"boxAppearance";
  case SettingsPage::QuickFind: return L"quickFind";
  case SettingsPage::Tabs: return L"tabs";
  case SettingsPage::ContextMenus: return L"contextMenus";
  case SettingsPage::ExplorerEntries: return L"explorerEntries";
  case SettingsPage::Preferences: return L"preferences";
  }
  return L"features";
}

SettingsPage parsePageKey(std::wstring_view key) {
  if (key == L"notes") return SettingsPage::Notes;
  if (key == L"doubleClick") return SettingsPage::DoubleClick;
  if (key == L"quickFolders") return SettingsPage::QuickFolders;
  if (key == L"boxAppearance") return SettingsPage::BoxAppearance;
  if (key == L"quickFind") return SettingsPage::QuickFind;
  if (key == L"tabs") return SettingsPage::Tabs;
  if (key == L"contextMenus") return SettingsPage::ContextMenus;
  if (key == L"explorerEntries") return SettingsPage::ExplorerEntries;
  if (key == L"preferences") return SettingsPage::Preferences;
  return SettingsPage::Features;
}

struct Bridge::Impl : std::enable_shared_from_this<Bridge::Impl> {
  Host host;
  std::atomic<bool> alive{true};
  std::mutex emitMutex;
  std::mutex stateMutex;

  // Context menu cached snapshot
  std::atomic<uint64_t> contextLoadSeq{0};
  context::Scene cachedScene = context::Scene::File;
  std::wstring cachedExtension;
  std::vector<context::ExistingItem> cachedOriginals;
  std::vector<context::Command> cachedCommands;
  bool cachedCommandsEnabled = false;

  // Explorer entries cached snapshot
  explorer_entries::Surface cachedSurface = explorer_entries::Surface::ThisPc;
  bool cachedRemovedView = false;
  std::vector<EntryRow> cachedEntries;

  // Update worker state
  std::atomic<bool> updateBusy{false};
  std::atomic<bool> installingManual{false};
  std::wstring updateStateKind = L"idle";
  std::wstring updateStatusText;
  std::wstring updatedVersion;
  std::optional<updater::Release> availableUpdate;

  explicit Impl(Host h) : host(std::move(h)) {}

  void emit(const std::wstring &eventName, const json::Value &payload) {
    if (!alive.load() || !host.emit) return;
    std::lock_guard lock(emitMutex);
    if (!alive.load()) return;
    host.emit(eventName, payload);
  }

  std::wstring iconUrlForKey(const std::wstring &key) {
    return L"https://shibakit.local/icon?k=" + key;
  }

  std::wstring registerContextIcon(HICON previewIcon, const std::wstring &iconSpec,
                                   const std::wstring &fallbackPath, bool isNoteFolderItem) {
    if (!host.icons) return {};
    const std::wstring keySource = previewIcon
        ? (L"ctxp:" + iconSpec + L"|" + fallbackPath + L"|" + std::to_wstring(reinterpret_cast<uintptr_t>(previewIcon)))
        : (L"ctx:" + iconSpec + L"|" + fallbackPath + L"|" + (isNoteFolderItem ? L"note" : L""));
    const std::wstring key = L"ctx_" + hashKey(keySource);
    if (host.icons->contains(key)) return iconUrlForKey(key);
    if (previewIcon && host.icons->registerIcon(key, previewIcon, 24)) return iconUrlForKey(key);
    if (!iconSpec.empty() || !fallbackPath.empty()) {
      if (host.icons->registerLocationIcon(key, iconSpec, fallbackPath, 24)) return iconUrlForKey(key);
    }
    if (isNoteFolderItem && host.instance && host.icons->registerResourceIcon(key, host.instance, IDI_SHIBAKIT, 24)) {
      return iconUrlForKey(key);
    }
    return {};
  }

  json::Value updatePayloadLocked() const {
    json::Object obj;
    obj[L"state"] = updateStateKind;
    obj[L"busy"] = updateBusy.load();
    obj[L"installing"] = installingManual.load();
    obj[L"status"] = updateStatusText;
    obj[L"updatedVersion"] = updatedVersion;
    if (availableUpdate) {
      json::Object rel;
      rel[L"version"] = availableUpdate->version;
      rel[L"notes"] = availableUpdate->notes.empty()
          ? std::wstring(lang::text(L"暂无详细更新说明。"))
          : availableUpdate->notes;
      obj[L"available"] = std::move(rel);
    } else {
      obj[L"available"] = nullptr;
    }
    return obj;
  }

  void runUpdateWork(bool manualCheck, bool installNow, bool automatic) {
    if (updateBusy.exchange(true)) return;
    if (installNow) installingManual.store(true);
    std::optional<updater::Release> releaseCopy;
    std::wstring version;
    {
      std::lock_guard lock(stateMutex);
      updateStateKind = installNow ? L"installing" : L"checking";
      updateStatusText = lang::text(installNow ? L"正在下载并安装…" : L"正在检查更新…");
      releaseCopy = availableUpdate;
      version = updatedVersion.empty() ? std::wstring(app::version) : updatedVersion;
    }
    if (installNow && !releaseCopy) {
      updateBusy.store(false);
      installingManual.store(false);
      throw fn::Error{lang::text(L"无法启动更新，请重试。")};
    }
    emit(L"update.state", [&] {
      std::lock_guard lock(stateMutex);
      return updatePayloadLocked();
    }());

    const bool modern = !installNow && navigation::modernInstallation();
    auto self = shared_from_this();
    std::thread([self, manualCheck, installNow, automatic, releaseCopy = std::move(releaseCopy), modern, version]() mutable {
      std::optional<updater::Release> found;
      std::wstring err;
      bool installed = false;
      try {
        if (installNow) {
          updater::install(*releaseCopy);
          installed = true;
        } else {
          found = updater::check(app::updateRepository, version, modern);
          if (automatic && found && !modern && navigation::canInstallAutomatically()) {
            installed = updater::install(*found, navigation::canInstallAutomatically);
          }
        }
      } catch (const fn::Error &e) {
        err = e.message;
      } catch (...) {
        err = lang::text(L"更新失败，请稍后重试。");
      }

      json::Value payload;
      bool shouldClose = false;
      {
        std::lock_guard lock(self->stateMutex);
        self->updateBusy.store(false);
        self->installingManual.store(false);
        if (installNow) {
          if (err.empty()) {
            self->updateStateKind = L"installed";
            self->updateStatusText.clear();
            shouldClose = true;
          } else {
            self->updateStateKind = L"error";
            self->updateStatusText = err;
          }
        } else if (automatic) {
          self->availableUpdate.reset();
          if (installed && found) {
            self->updatedVersion = found->version;
            self->updateStateKind = L"installedAuto";
            self->updateStatusText = lang::format(L"已安装 ShibaKit {0}。重新打开设置即可使用新版。", {self->updatedVersion});
          } else if (found) {
            self->availableUpdate = found;
            self->updateStateKind = L"available";
            self->updateStatusText = lang::format(L"发现可用更新 {0}。", {found->version});
            if (!err.empty()) self->updateStatusText += L"\n" + err;
          } else {
            self->updateStateKind = err.empty() ? L"idle" : L"error";
            self->updateStatusText = err;
          }
        } else if (manualCheck) {
          if (!err.empty()) {
            self->updateStateKind = L"error";
            self->updateStatusText = err;
          } else if (found) {
            self->availableUpdate = found;
            self->updateStateKind = L"availablePrompt";
            self->updateStatusText = lang::format(L"发现可用更新 {0}。", {found->version});
          } else {
            self->availableUpdate.reset();
            self->updateStateKind = L"upToDate";
            if (self->updatedVersion.empty()) self->updateStatusText.clear();
          }
        }
        payload = self->updatePayloadLocked();
      }
      self->emit(L"update.state", payload);
      if (shouldClose && self->alive.load() && self->host.onClose) {
        self->host.onClose();
      }
    }).detach();
  }

  json::Value buildQuickList() {
    const auto state = quick::load();
    auto mapPaths = [&](const std::vector<std::wstring> &paths) {
      json::Array arr;
      for (const auto &p : paths) {
        json::Object item;
        item[L"path"] = p;
        item[L"name"] = folderDisplayName(p);
        if (host.icons) {
          const std::wstring key = L"qf_" + hashKey(p);
          if (host.icons->registerFileIcon(key, p, 24)) item[L"iconUrl"] = iconUrlForKey(key);
        }
        arr.push_back(std::move(item));
      }
      return arr;
    };
    json::Object res;
    res[L"pins"] = mapPaths(state.pins);
    res[L"history"] = mapPaths(state.history);
    res[L"pinLimit"] = static_cast<std::int64_t>(quick::pinLimit);
    res[L"historyLimit"] = static_cast<std::int64_t>(quick::historyLimit);
    return res;
  }

  json::Value serializeCommand(const context::Command &cmd, size_t index) {
    json::Object obj;
    obj[L"index"] = static_cast<std::int64_t>(index);
    obj[L"name"] = cmd.name;
    obj[L"scene"] = sceneKey(cmd.scene);
    obj[L"extension"] = cmd.extension;
    obj[L"mode"] = modeKey(cmd.mode);
    obj[L"program"] = cmd.program;
    obj[L"arguments"] = cmd.arguments;
    obj[L"directory"] = cmd.directory;
    obj[L"pathFilter"] = cmd.pathFilter;
    obj[L"icon"] = cmd.icon;
    obj[L"enabled"] = cmd.enabled;
    obj[L"includeChildren"] = cmd.includeChildren;
    obj[L"initials"] = initialsSearchKey(cmd.name);
    try { obj[L"preview"] = context::previewCommand(cmd); }
    catch (...) { obj[L"preview"] = L""; }
    const auto iconUrl = registerContextIcon(nullptr, cmd.icon, cmd.program, false);
    if (!iconUrl.empty()) obj[L"iconUrl"] = iconUrl;
    return obj;
  }

  json::Value serializeOriginalRow(const context::ExistingItem &item, size_t rowIndex,
                                   HICON previewIcon, bool isChild) {
    json::Object obj;
    obj[L"index"] = static_cast<std::int64_t>(rowIndex);
    obj[L"label"] = item.label;
    obj[L"registeredLabel"] = item.registeredLabel;
    obj[L"source"] = item.source;
    obj[L"command"] = item.command;
    obj[L"program"] = item.program;
    obj[L"arguments"] = item.arguments;
    obj[L"icon"] = item.icon;
    obj[L"canHide"] = item.canHide;
    obj[L"hidden"] = item.hidden;
    obj[L"managed"] = item.managed;
    obj[L"canEdit"] = item.canEdit;
    obj[L"separator"] = item.label.empty();
    obj[L"isChild"] = isChild;
    obj[L"shellBlock"] = item.shellBlock;
    obj[L"handlerRegistration"] = item.handlerRegistration;
    obj[L"shellBlockId"] = item.shellBlockId;
    obj[L"noteOperation"] = static_cast<std::int64_t>(item.noteOperation);
    obj[L"initials"] = initialsSearchKey(item.label + L" " + item.registeredLabel);
    if (!item.label.empty()) {
      const bool noteItem = item.noteOperation >= 0 ||
          (item.source.empty() && std::any_of(std::begin(fn::titles), std::end(fn::titles),
                                              [&](const auto *caption) { return item.label == lang::text(caption); }));
      const auto iconUrl = registerContextIcon(previewIcon, item.icon, item.sendTo ? item.source : L"", noteItem);
      if (!iconUrl.empty()) obj[L"iconUrl"] = iconUrl;
    }
    return obj;
  }

  void startContextLoad(context::Scene scene, std::wstring ext, bool preview) {
    if (scene == context::Scene::Extension) ext = normalizeExtension(std::move(ext));
    const uint64_t seq = ++contextLoadSeq;
    auto self = shared_from_this();
    std::thread([self, seq, scene, ext, preview]() {
      const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
      struct CoScope {
        bool ok;
        ~CoScope() { if (ok) CoUninitialize(); }
      } co{SUCCEEDED(hr)};

      if (preview) {
        json::Object progress;
        progress[L"seq"] = static_cast<std::int64_t>(seq);
        progress[L"stage"] = L"readingShell";
        self->emit(L"context.progress", progress);
      }

      try {
        auto registered = context::inventory(scene, ext);
        const bool enabled = context::commandsEnabled();
        auto commands = context::loadCommands();
        if (scene == context::Scene::Folder) {
          for (int op = 0; op < 3; ++op) {
            context::ExistingItem item;
            item.label = lang::text(fn::titles[op]);
            item.noteOperation = op;
            item.canHide = true;
            item.hidden = !navigation::notesEnabled() || navigation::noteCommandHidden(op);
            registered.push_back(std::move(item));
          }
        }
        std::vector<std::wstring> handlerCandidates, hiddenHandlers;
        for (const auto &entry : registered) {
          if (!entry.shellBlock) continue;
          auto &candidates = entry.hidden ? hiddenHandlers : handlerCandidates;
          if ((!entry.hidden || (entry.managed && entry.canHide)) &&
              std::find(candidates.begin(), candidates.end(), entry.shellBlockId) == candidates.end()) {
            candidates.push_back(entry.shellBlockId);
          }
        }
        std::vector<context::MenuPreviewItem> hiddenItems;
        std::vector<context::MenuPreviewItem> shellOrder;
        if (preview) {
          shellOrder = readActualOrder(scene, ext, handlerCandidates, hiddenHandlers, hiddenItems);
        }

        if (seq != self->contextLoadSeq.load() || !self->alive.load()) return;

        std::vector<context::ExistingItem> flatItems;
        std::vector<context::MenuIcon> flatIcons;
        std::vector<bool> flatIsChild;
        std::vector<int> flatParent;
        std::vector<bool> matched(registered.size());

        auto sameName = [](const std::wstring &a, const std::wstring &b) {
          return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
        };

        auto addRow = [&](context::ExistingItem item, const context::MenuPreviewItem *prev) {
          const int parentIdx = static_cast<int>(flatItems.size());
          auto children = std::move(item.children);
          flatItems.push_back(std::move(item));
          flatIcons.push_back(prev ? prev->icon : context::MenuIcon{});
          flatIsChild.push_back(false);
          flatParent.push_back(-1);

          if (prev && !prev->children.empty()) {
            for (const auto &child : prev->children) {
              context::ExistingItem row;
              if (!child.separator) {
                const auto found = std::find_if(children.begin(), children.end(), [&](const auto &cand) {
                  return sameName(cand.label, child.caption);
                });
                if (found != children.end()) row = std::move(*found);
                row.label = child.caption;
                row.hidden = row.hidden || flatItems[size_t(parentIdx)].hidden;
              }
              flatItems.push_back(std::move(row));
              flatIcons.push_back(child.icon);
              flatIsChild.push_back(true);
              flatParent.push_back(parentIdx);
            }
          } else {
            for (auto &child : children) {
              flatItems.push_back(std::move(child));
              flatIcons.emplace_back();
              flatIsChild.push_back(true);
              flatParent.push_back(parentIdx);
            }
          }
        };

        for (const auto &prev : shellOrder) {
          context::ExistingItem item;
          if (!prev.separator) {
            for (size_t i = 0; i < registered.size(); ++i) {
              const auto &candidate = registered[i];
              if (candidate.hidden) continue;
              const bool handlerMatch = candidate.shellBlock && !prev.handlerClsid.empty() &&
                  sameName(candidate.shellBlockId, prev.handlerClsid);
              const bool verbMatch = prev.handlerClsid.empty() && !candidate.shellBlock &&
                  !matched[i] && sameName(candidate.label, prev.caption);
              if (!handlerMatch && !verbMatch) continue;
              matched[i] = true;
              item = candidate;
              break;
            }
            item.label = prev.caption;
          }
          addRow(std::move(item), &prev);
        }
        for (size_t i = 0; i < registered.size(); ++i) {
          if (matched[i]) continue;
          auto &entry = registered[i];
          bool hasPrev = false;
          if (entry.shellBlock && entry.hidden && entry.managed) {
            for (const auto &prev : hiddenItems) {
              if (!sameName(entry.shellBlockId, prev.handlerClsid)) continue;
              auto item = entry;
              item.label = prev.caption;
              addRow(std::move(item), &prev);
              hasPrev = true;
            }
          }
          if (!hasPrev) addRow(std::move(entry), nullptr);
        }

        if (seq != self->contextLoadSeq.load() || !self->alive.load()) return;

        json::Array originalsJson;
        for (size_t i = 0; i < flatItems.size(); ++i) {
          auto obj = self->serializeOriginalRow(flatItems[i], i, flatIcons[i].get(), flatIsChild[i]).asObject();
          obj[L"parentIndex"] = flatParent[i];
          originalsJson.push_back(std::move(obj));
        }

        json::Array commandsJson;
        for (size_t i = 0; i < commands.size(); ++i) {
          commandsJson.push_back(self->serializeCommand(commands[i], i));
        }

        {
          std::lock_guard lock(self->stateMutex);
          if (seq != self->contextLoadSeq.load()) return;
          self->cachedScene = scene;
          self->cachedExtension = ext;
          self->cachedOriginals = std::move(flatItems);
          self->cachedCommands = std::move(commands);
          self->cachedCommandsEnabled = enabled;
        }

        json::Object payload;
        payload[L"seq"] = static_cast<std::int64_t>(seq);
        payload[L"scene"] = sceneKey(scene);
        payload[L"extension"] = ext;
        payload[L"preview"] = preview;
        payload[L"enabled"] = enabled;
        payload[L"originals"] = std::move(originalsJson);
        payload[L"commands"] = std::move(commandsJson);
        self->emit(L"context.loaded", payload);
      } catch (const fn::Error &e) {
        if (seq == self->contextLoadSeq.load()) {
          json::Object err;
          err[L"seq"] = static_cast<std::int64_t>(seq);
          err[L"error"] = e.message;
          self->emit(L"context.loaded", err);
        }
      } catch (...) {
        if (seq == self->contextLoadSeq.load()) {
          json::Object err;
          err[L"seq"] = static_cast<std::int64_t>(seq);
          err[L"error"] = lang::text(L"右键菜单加载失败，请刷新重试。");
          self->emit(L"context.loaded", err);
        }
      }
    }).detach();
  }

  json::Value buildEntriesList(explorer_entries::Surface surface, bool removedView) {
    if (surface != explorer_entries::Surface::ThisPc) removedView = false;
    auto custom = explorer_entries::customEntries(surface);
    auto owned = custom;
    for (const auto other : {explorer_entries::Surface::ThisPc, explorer_entries::Surface::Navigation}) {
      if (other == surface) continue;
      const auto entries = explorer_entries::customEntries(other);
      owned.insert(owned.end(), entries.begin(), entries.end());
    }

    struct DisplayRow {
      EntryRow row;
      this_pc_view::Group group = this_pc_view::Group::Folders;
      int iconIndex = -1;
    };

    std::vector<DisplayRow> next;
    for (auto &entry : explorer_entries::inventory(surface)) {
      const auto sameId = [&](const auto &own) { return !_wcsicmp(entry.id.c_str(), own.id.c_str()); };
      if (std::none_of(owned.begin(), owned.end(), sameId)) next.push_back({std::move(entry)});
    }
    if (surface == explorer_entries::Surface::Desktop) {
      for (auto &entry : desktop_folder_links::inventory()) {
        if (std::none_of(custom.begin(), custom.end(),
                         [&](const auto &own) { return !_wcsicmp(entry.path.c_str(), own.shortcut.c_str()); })) {
          next.push_back({std::move(entry)});
        }
      }
    }
    for (auto &entry : custom) {
      if (!entry.shortcut.empty()) entry.name = fn::fs::path(entry.shortcut).stem().native();
      next.push_back({std::move(entry)});
    }

    const auto nameOf = [](const EntryRow &row) -> const std::wstring & {
      return std::visit([](const auto &entry) -> const std::wstring & { return entry.name; }, row);
    };

    if (surface == explorer_entries::Surface::ThisPc) {
      std::vector<DisplayRow> ordered;
      for (auto &item : this_pc_view::items()) {
        auto match = std::find_if(next.begin(), next.end(), [&](const auto &row) {
          return !item.id.empty() && std::visit([&](const auto &entry) {
            return !_wcsicmp(entryIdentity(entry).c_str(), item.id.c_str());
          }, row.row);
        });
        if (match == next.end()) {
          const auto group = item.group;
          const auto icon = item.iconIndex;
          ordered.push_back({std::move(item), group, icon});
        } else {
          std::visit([&](auto &entry) {
            entry.name = item.name;
            if (entry.target.empty()) entry.target = item.target;
          }, match->row);
          ordered.push_back({std::move(match->row), item.group, item.iconIndex});
          next.erase(match);
        }
      }
      for (auto &row : next) {
        row.group = std::holds_alternative<explorer_entries::CustomEntry>(row.row)
            ? this_pc_view::Group::Folders
            : this_pc_view::classify(std::get<explorer_entries::Entry>(row.row).id);
        const auto firstDrive = std::find_if(ordered.begin(), ordered.end(), [](const auto &existing) {
          const auto *native = std::get_if<this_pc_view::Item>(&existing.row);
          return existing.group == this_pc_view::Group::Drives && native &&
                 native->target.size() == 3 && native->target[1] == L':' && native->target[2] == L'\\';
        });
        if (row.group == this_pc_view::Group::Drives) ordered.insert(firstDrive, std::move(row));
        else ordered.push_back(std::move(row));
      }
      next = std::move(ordered);

      std::erase_if(next, [&](const auto &display) {
        if (const auto *entry = std::get_if<explorer_entries::Entry>(&display.row))
          return explorer_entries::isRemoved(surface, entry->id) != removedView;
        if (const auto *native = std::get_if<this_pc_view::Item>(&display.row))
          return removedView || explorer_entries::isRemoved(surface, native->id);
        return removedView;
      });
    } else {
      std::stable_sort(next.begin(), next.end(), [&](const auto &a, const auto &b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, nameOf(a.row).c_str(), -1,
                               nameOf(b.row).c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
      });
    }

    ComPtr<IImageList> systemLarge;
    SHGetImageList(SHIL_EXTRALARGE, IID_PPV_ARGS(&systemLarge));

    DWORD iconViewVal = 0, viewBytes = sizeof(iconViewVal);
    RegGetValueW(HKEY_CURRENT_USER, settingsKey, viewPreference, RRF_RT_REG_DWORD,
                 nullptr, &iconViewVal, &viewBytes);

    json::Array itemsJson;
    std::vector<EntryRow> storedRows;
    storedRows.reserve(next.size());

    for (const auto &display : next) {
      const auto &row = display.row;
      storedRows.push_back(row);
      json::Object obj;
      const auto uid = entryUid(row);
      obj[L"uid"] = uid;
      obj[L"group"] = static_cast<std::int64_t>(display.group);

      std::wstring iconSpec;
      std::visit([&](const auto &entry) {
        using T = std::decay_t<decltype(entry)>;
        obj[L"name"] = entry.name;
        obj[L"target"] = entry.target;
        if constexpr (entryHasVisibility<T>) {
          obj[L"hidden"] = entry.hidden;
          obj[L"changed"] = entry.changed;
          obj[L"canChange"] = entry.canChange;
          obj[L"restorable"] = entry.canChange && entry.changed;
          iconSpec = entry.iconLocation;
        } else {
          obj[L"hidden"] = false;
          obj[L"changed"] = false;
          obj[L"canChange"] = false;
          obj[L"restorable"] = false;
        }
        if constexpr (std::is_same_v<T, explorer_entries::CustomEntry>) {
          obj[L"kind"] = L"custom";
          obj[L"sourceText"] = lang::text(L"ShibaKit");
          obj[L"statusText"] = lang::text(L"已添加");
          obj[L"shortcut"] = entry.shortcut;
          obj[L"canRemove"] = true;
        } else if constexpr (std::is_same_v<T, desktop_folder_links::Entry>) {
          obj[L"kind"] = L"link";
          obj[L"sourceText"] = lang::text(entry.shared ? L"共享桌面快捷方式" : L"桌面快捷方式");
          obj[L"statusText"] = lang::text(entry.hidden ? L"已隐藏" : L"显示中");
          obj[L"shortcut"] = entry.path;
          obj[L"canRemove"] = false;
        } else if constexpr (std::is_same_v<T, explorer_entries::Entry>) {
          obj[L"kind"] = L"entry";
          obj[L"id"] = entry.id;
          obj[L"sourceText"] = lang::text(L"系统或其他软件");
          obj[L"statusText"] = lang::text(removedView ? L"已移除" : entry.hidden ? L"已隐藏" : L"显示中");
          obj[L"canRemove"] = surface == explorer_entries::Surface::ThisPc && entry.canChange;
        } else {
          obj[L"kind"] = L"native";
          obj[L"id"] = entry.id;
          obj[L"sourceText"] = lang::text(L"系统或其他软件");
          obj[L"statusText"] = lang::text(L"只读");
          obj[L"canRemove"] = false;
        }
      }, row);

      if (host.icons) {
        const std::wstring key = L"ent_" + hashKey(surfaceKey(surface) + L"|" + uid + L"|" + iconSpec);
        if (!host.icons->contains(key)) {
          bool registered = false;
          if (!iconSpec.empty()) {
            registered = host.icons->registerLocationIcon(key, iconSpec, L"", 40);
          }
          if (!registered && systemLarge && display.iconIndex >= 0) {
            HICON sysIcon = nullptr;
            if (SUCCEEDED(systemLarge->GetIcon(display.iconIndex, ILD_NORMAL, &sysIcon)) && sysIcon) {
              registered = host.icons->registerIcon(key, sysIcon, 40);
              DestroyIcon(sysIcon);
            }
          }
          if (!registered) {
            const auto targetPath = obj[L"target"].asString();
            registered = host.icons->registerFileIcon(key, targetPath, 40);
          }
        }
        if (host.icons->contains(key)) obj[L"iconUrl"] = iconUrlForKey(key);
      }

      itemsJson.push_back(std::move(obj));
    }

    {
      std::lock_guard lock(stateMutex);
      cachedSurface = surface;
      cachedRemovedView = removedView;
      cachedEntries = std::move(storedRows);
    }

    json::Object res;
    res[L"surface"] = surfaceKey(surface);
    res[L"removedView"] = removedView;
    res[L"iconView"] = iconViewVal != 0;
    res[L"items"] = std::move(itemsJson);
    return res;
  }
};

Bridge::Bridge(Host host) : impl_(std::make_shared<Impl>(std::move(host))) {}

Bridge::~Bridge() {
  impl_->alive.store(false);
}

bool Bridge::isInstallingUpdate() const {
  return impl_->installingManual.load();
}

void Bridge::startAutomaticUpdateIfDue() {
  if (navigation::claimAutomaticCheck()) {
    impl_->runUpdateWork(false, false, true);
  }
}

json::Value Bridge::themePayload() const {
  const auto mode = ui::configuredTheme();
  const auto pal = ui::palette(mode);
  json::Object obj;
  obj[L"mode"] = themeModeKey(mode);
  obj[L"dark"] = pal.dark;
  obj[L"highContrast"] = pal.highContrast;
  obj[L"mica"] = impl_->host.mica && !pal.highContrast;
  obj[L"accentHex"] = readAccentHex(pal.dark, pal.highContrast, pal.accent);
  return obj;
}

json::Value Bridge::languagePayload() const {
  const auto settings = lang::settings();
  json::Object strings;
  for (const auto &[k, v] : lang::translationsMap()) {
    strings.emplace(k, v);
  }
  json::Object obj;
  obj[L"choice"] = static_cast<std::int64_t>(settings.choice);
  obj[L"customName"] = settings.customName;
  obj[L"strings"] = std::move(strings);
  return obj;
}

json::Value Bridge::handle(const std::wstring &method, const json::Value &params, SettingsPage initialPage) {
  if (method == L"app.bootstrap") {
    if (impl_->host.icons && impl_->host.instance && !impl_->host.icons->contains(L"app")) {
      impl_->host.icons->registerResourceIcon(L"app", impl_->host.instance, IDI_SHIBAKIT, 48);
    }
    json::Object res;
    res[L"version"] = std::wstring(app::version);
    res[L"arch"] = L"x64";
    res[L"initialPage"] = pageKey(initialPage);
    res[L"appIconUrl"] = L"https://shibakit.local/app-icon.png";
    res[L"theme"] = themePayload();
    res[L"language"] = languagePayload();
    res[L"settings"] = serializeCoreSettings(navigation::readCoreSettings());
    {
      std::lock_guard lock(impl_->stateMutex);
      res[L"update"] = impl_->updatePayloadLocked();
    }
    return res;
  }

  if (method == L"features.setNotes") {
    const auto s = navigation::readCoreSettings();
    const bool enabled = params.flag(L"enabled");
    navigation::applyCoreSettings(enabled, s.action, s.preferred, s.quick, s.dialogs, s.theme, s.tabs, s.preferNewTab);
    navigation::reload();
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setNoteCommand") {
    const int op = static_cast<int>(params.num(L"op", -1));
    const bool hidden = params.flag(L"hidden");
    navigation::setNoteCommandHidden(op, hidden);
    navigation::syncNoteMenus();
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setDoubleClick") {
    const auto s = navigation::readCoreSettings();
    const bool enabled = params.has(L"enabled") ? params.flag(L"enabled") : (s.action != Action::Off);
    const Action preferred = params.has(L"preferred") ? parsePreferredAction(params.str(L"preferred")) : s.preferred;
    const Action action = enabled ? preferred : Action::Off;
    navigation::applyCoreSettings(s.notes, action, preferred, s.quick, s.dialogs, s.theme, s.tabs, s.preferNewTab);
    navigation::reload();
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setQuickFolders") {
    const auto s = navigation::readCoreSettings();
    const bool quick = params.has(L"enabled") ? params.flag(L"enabled") : s.quick;
    const bool dialogs = params.has(L"dialogs") ? params.flag(L"dialogs") : s.dialogs;
    navigation::applyCoreSettings(s.notes, s.action, s.preferred, quick, dialogs, s.theme, s.tabs, s.preferNewTab);
    if (impl_->host.window) quick::syncHelper(quick::executable());
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setElevatedDialog") {
    const bool want = params.flag(L"enabled");
    if (!impl_->host.window) {
      navigation::setElevatedDialogQuickEnabled(want);
    } else {
      quick::configureElevatedHelper(quick::executable(), want);
    }
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setDesktopGroups") {
    const auto s = navigation::readCoreSettings();
    const bool enabled = params.flag(L"enabled");
    navigation::applyCoreSettings(s.notes, s.action, s.preferred, s.quick, s.dialogs, s.theme, s.tabs, s.preferNewTab,
                                  s.boxStyle, enabled);
    if (impl_->host.window && !desktop_groups::sync())
      throw fn::Error{lang::text(L"设置已保存，但无法应用桌面盒子设置。请再次点击保存。")};
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.openDesktopGroupsManager") {
    if (!desktop_groups::showManager())
      throw fn::Error{lang::text(L"无法打开桌面盒子管理。")};
    return json::Object{{L"ok", true}};
  }

  if (method == L"features.previewBoxStyle" || method == L"features.saveBoxStyle") {
    desktop_groups::Appearance style = desktop_groups::configuredAppearance();
    style.glass = params.has(L"glass") ? params.flag(L"glass") : style.glass;
    style.shadow = params.has(L"shadow") ? params.flag(L"shadow") : style.shadow;
    style.radius = static_cast<DWORD>(std::clamp<std::int64_t>(params.num(L"radius", style.radius), 0, 20));
    style.shadowOpacity = static_cast<DWORD>(std::clamp<std::int64_t>(params.num(L"shadowOpacity", style.shadowOpacity), 0, 100));
    style.shadowBlur = static_cast<DWORD>(std::clamp<std::int64_t>(params.num(L"shadowBlur", style.shadowBlur), 1, 32));
    style.shadowOffset = static_cast<DWORD>(std::clamp<std::int64_t>(params.num(L"shadowOffset", style.shadowOffset), 0, 20));
    if (method == L"features.previewBoxStyle") {
      if (impl_->host.window) desktop_groups::previewAppearance(style);
      return serializeBoxStyle(style);
    }
    const auto s = navigation::readCoreSettings();
    navigation::applyCoreSettings(s.notes, s.action, s.preferred, s.quick, s.dialogs, s.theme, s.tabs, s.preferNewTab,
                                  style, s.desktopGroups);
    if (impl_->host.window) desktop_groups::restoreAppearance();
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setQuickFindMaster") {
    const auto previous = quick_find::settings();
    const auto updated = navigation::toggleQuickFindMaster(params.flag(L"enabled"));
    if (impl_->host.window && (updated.explorer != previous.explorer || updated.dialogs != previous.dialogs)) {
      quick::syncHelper(quick::executable());
    }
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.saveQuickFind") {
    const auto previous = quick_find::settings();
    auto options = previous;
    if (params.has(L"boxes")) options.boxes = params.flag(L"boxes");
    if (params.has(L"lists")) options.lists = params.flag(L"lists");
    if (params.has(L"explorer")) options.explorer = params.flag(L"explorer");
    if (params.has(L"dialogs")) options.dialogs = params.flag(L"dialogs");
    if (params.has(L"openFolders")) options.openFolders = params.flag(L"openFolders");
    if (params.has(L"openFiles")) options.openFiles = params.flag(L"openFiles");
    if (params.has(L"atPointer")) options.atPointer = params.flag(L"atPointer");
    if (params.has(L"showIcons")) options.showIcons = params.flag(L"showIcons");
    if (params.has(L"visibleRows")) {
      options.visibleRows = static_cast<unsigned>(std::clamp<std::int64_t>(params.num(L"visibleRows", 9), 5, 12));
    }
    const auto err = quick_find::saveSettings(options);
    if (err != ERROR_SUCCESS) fn::fail(L"无法保存快捷搜索设置。", err);
    if (impl_->host.window && (options.explorer != previous.explorer || options.dialogs != previous.dialogs)) {
      quick::syncHelper(quick::executable());
    }
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"features.setTabs") {
    const auto s = navigation::readCoreSettings();
    const bool tabs = params.has(L"enabled") ? params.flag(L"enabled") : s.tabs;
    const bool preferNewTab = params.has(L"preferNewTab") ? params.flag(L"preferNewTab") : s.preferNewTab;
    navigation::applyCoreSettings(s.notes, s.action, s.preferred, s.quick, s.dialogs, s.theme, tabs, preferNewTab);
    navigation::TabsActivation status{};
    if (impl_->host.window) {
      navigation::reload();
      status = navigation::syncTabs();
    }
    json::Object res = serializeCoreSettings(navigation::readCoreSettings()).asObject();
    json::Object tabsStatus;
    tabsStatus[L"windows"] = static_cast<std::int64_t>(status.windows);
    tabsStatus[L"requested"] = static_cast<std::int64_t>(status.requested);
    tabsStatus[L"visible"] = static_cast<std::int64_t>(status.visible);
    res[L"tabsStatus"] = std::move(tabsStatus);
    return res;
  }

  // Quick Folders
  if (method == L"quick.list") {
    return impl_->buildQuickList();
  }
  if (method == L"quick.addPin") {
    const auto path = pickFolderDialog(impl_->host.window, lang::text(L"选择要置顶的文件夹"));
    if (path.empty()) return json::Object{{L"cancelled", true}};
    quick::pin(path, true);
    return impl_->buildQuickList();
  }
  if (method == L"quick.removePin") {
    quick::pin(params.str(L"path"), false);
    return impl_->buildQuickList();
  }
  if (method == L"quick.movePin") {
    const int dir = params.num(L"direction", 0) < 0 ? -1 : 1;
    quick::movePin(params.str(L"path"), dir);
    return impl_->buildQuickList();
  }
  if (method == L"quick.pinFromHistory") {
    quick::pin(params.str(L"path"), true);
    return impl_->buildQuickList();
  }
  if (method == L"quick.clearHistory") {
    quick::clearHistory();
    return impl_->buildQuickList();
  }
  if (method == L"quick.openFolder") {
    const auto path = params.str(L"path");
    const auto attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0)
      throw fn::Error{lang::text(L"无法打开这个文件夹。")};
    ShellExecuteW(impl_->host.window, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return json::Object{{L"ok", true}};
  }

  // Context Menus
  if (method == L"context.load") {
    const auto scene = parseSceneKey(params.str(L"scene", L"file"));
    const auto ext = params.str(L"extension");
    const bool preview = params.flag(L"preview", false);
    impl_->startContextLoad(scene, ext, preview);
    return json::Object{{L"started", true}, {L"seq", static_cast<std::int64_t>(impl_->contextLoadSeq.load())}};
  }

  if (method == L"context.extensions") {
    std::array<std::vector<std::wstring>, 26> groups;
    HKEY classes = nullptr;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, nullptr, 0, KEY_ENUMERATE_SUB_KEYS, &classes) == ERROR_SUCCESS) {
      for (DWORD index = 0;; ++index) {
        wchar_t key[256]{};
        DWORD length = ARRAYSIZE(key);
        const auto result = RegEnumKeyExW(classes, index, key, &length, nullptr, nullptr, nullptr, nullptr);
        if (result == ERROR_NO_MORE_ITEMS) break;
        if (result == ERROR_MORE_DATA) continue;
        if (result != ERROR_SUCCESS) break;
        if (length > 1 && length <= 32 && key[0] == L'.' && iswalpha(key[1]) &&
            std::wstring_view(key + 1, length - 1).find_first_not_of(
                L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::wstring_view::npos) {
          groups[size_t(towupper(key[1]) - L'A')].emplace_back(key, length);
        }
      }
      RegCloseKey(classes);
    }
    json::Object res;
    for (size_t i = 0; i < groups.size(); ++i) {
      std::sort(groups[i].begin(), groups[i].end(), [](const auto &a, const auto &b) {
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
      });
      json::Array arr;
      for (const auto &ext : groups[i]) arr.push_back(ext);
      wchar_t letter[2]{static_cast<wchar_t>(L'A' + i), L'\0'};
      res[letter] = std::move(arr);
    }
    return res;
  }

  if (method == L"context.setEnabled") {
    const bool enabled = params.flag(L"enabled");
    auto cmds = context::loadCommands();
    context::saveCommands(enabled, cmds, quick::executable());
    size_t conflicts = 0;
    if (!enabled) conflicts = context::restoreAll();
    {
      std::lock_guard lock(impl_->stateMutex);
      impl_->cachedCommandsEnabled = enabled;
      impl_->cachedCommands = std::move(cmds);
    }
    return json::Object{{L"enabled", enabled}, {L"conflicts", static_cast<std::int64_t>(conflicts)}};
  }

  if (method == L"context.toggleOriginal") {
    const size_t idx = static_cast<size_t>(params.num(L"index", -1));
    context::ExistingItem item;
    bool active = false;
    std::vector<context::Command> commands;
    {
      std::lock_guard lock(impl_->stateMutex);
      if (idx >= impl_->cachedOriginals.size()) throw fn::Error{lang::text(L"右键菜单操作失败。")};
      item = impl_->cachedOriginals[idx];
      active = impl_->cachedCommandsEnabled;
      commands = impl_->cachedCommands;
    }
    if (!item.canHide) return json::Object{{L"ok", false}};
    if (item.noteOperation >= 0) {
      const bool nextHidden = !item.hidden;
      if (!nextHidden && !navigation::notesEnabled()) {
        const auto s = navigation::readCoreSettings();
        for (int op = 0; op < 3; ++op) navigation::setNoteCommandHidden(op, op != item.noteOperation);
        navigation::applyCoreSettings(true, s.action, s.preferred, s.quick, s.dialogs, s.theme, s.tabs, s.preferNewTab);
        navigation::reload();
      } else {
        navigation::setNoteCommandHidden(item.noteOperation, nextHidden);
        navigation::syncNoteMenus();
      }
      return json::Object{{L"ok", true}, {L"reload", true}};
    }
    if (!item.hidden && !active) {
      context::saveCommands(true, commands, quick::executable());
      std::lock_guard lock(impl_->stateMutex);
      impl_->cachedCommandsEnabled = true;
    }
    const bool hide = !item.hidden;
    context::setHidden(item, hide);
    return json::Object{{L"ok", true}, {L"reload", true}};
  }

  if (method == L"context.editAppearance") {
    const size_t idx = static_cast<size_t>(params.num(L"index", -1));
    context::ExistingItem item;
    {
      std::lock_guard lock(impl_->stateMutex);
      if (idx >= impl_->cachedOriginals.size()) throw fn::Error{lang::text(L"右键菜单操作失败。")};
      item = impl_->cachedOriginals[idx];
    }
    context::setAppearance(item, params.str(L"name"), params.str(L"icon"));
    return json::Object{{L"ok", true}};
  }

  if (method == L"context.restoreOriginal") {
    const size_t idx = static_cast<size_t>(params.num(L"index", -1));
    context::ExistingItem item;
    {
      std::lock_guard lock(impl_->stateMutex);
      if (idx >= impl_->cachedOriginals.size()) throw fn::Error{lang::text(L"右键菜单操作失败。")};
      item = impl_->cachedOriginals[idx];
    }
    context::restore(item);
    return json::Object{{L"ok", true}};
  }

  if (method == L"context.restoreAll") {
    const size_t conflicts = context::restoreAll();
    return json::Object{{L"conflicts", static_cast<std::int64_t>(conflicts)}};
  }

  if (method == L"context.openRegistry") {
    const auto source = params.str(L"source");
    if (!source.starts_with(L"HKCU\\") && !source.starts_with(L"HKLM\\"))
      throw fn::Error{lang::text(L"无法打开注册表位置。")};
    auto path = std::wstring(source.starts_with(L"HKCU") ? L"HKEY_CURRENT_USER" : L"HKEY_LOCAL_MACHINE") + source.substr(4);
    auto self = impl_;
    std::thread([self, path = std::move(path)]() mutable {
      const DWORD err = openRegistryKeyInRegedit(std::move(path));
      if (err != ERROR_SUCCESS && self->alive.load()) {
        self->emit(L"ui.toast", json::Object{{L"kind", L"error"}, {L"message", lang::text(L"无法打开注册表位置。")}});
      }
    }).detach();
    return json::Object{{L"started", true}};
  }

  if (method == L"context.previewCommand") {
    context::Command cmd;
    cmd.scene = parseSceneKey(params.str(L"scene", L"file"));
    cmd.extension = normalizeExtension(params.str(L"extension"));
    cmd.mode = parseCommandMode(params.str(L"mode", L"program"));
    cmd.name = params.str(L"name");
    if (cmd.name.find_first_not_of(L" \t") == std::wstring::npos) cmd.name = L"Preview";
    cmd.program = params.str(L"program");
    cmd.arguments = params.str(L"arguments");
    cmd.directory = params.str(L"directory");
    cmd.pathFilter = params.str(L"pathFilter");
    cmd.icon = params.str(L"icon");
    cmd.includeChildren = params.flag(L"includeChildren");
    std::wstring preview;
    try { preview = context::previewCommand(cmd); } catch (...) {}
    return json::Object{{L"preview", preview}};
  }

  if (method == L"context.saveCommand") {
    const std::int64_t idx = params.num(L"index", -1);
    const auto &c = params.find(L"command") ? *params.find(L"command") : params;
    context::Command value;
    value.scene = parseSceneKey(c.str(L"scene", L"file"));
    if (value.scene == context::Scene::Extension) value.extension = normalizeExtension(c.str(L"extension"));
    value.mode = parseCommandMode(c.str(L"mode", L"program"));
    value.name = c.str(L"name");
    value.program = c.str(L"program");
    value.arguments = c.str(L"arguments");
    value.directory = c.str(L"directory");
    value.pathFilter = c.str(L"pathFilter");
    value.icon = c.str(L"icon");
    value.includeChildren = c.flag(L"includeChildren");
    value.enabled = c.has(L"enabled") ? c.flag(L"enabled") : true;

    const bool hasPayload = (value.mode == context::Mode::Program || value.mode == context::Mode::Url)
        ? !value.program.empty()
        : !value.arguments.empty();
    if (value.name.empty() || !hasPayload)
      throw fn::Error{lang::text(L"请填写菜单名称和要执行的内容。")};

    auto commands = context::loadCommands();
    const bool enabled = context::commandsEnabled();
    if (idx >= 0 && static_cast<size_t>(idx) < commands.size()) {
      commands[static_cast<size_t>(idx)] = std::move(value);
    } else {
      commands.push_back(std::move(value));
    }
    context::saveCommands(enabled, commands, quick::executable());
    json::Array list;
    for (size_t i = 0; i < commands.size(); ++i) list.push_back(impl_->serializeCommand(commands[i], i));
    {
      std::lock_guard lock(impl_->stateMutex);
      impl_->cachedCommands = std::move(commands);
      impl_->cachedCommandsEnabled = enabled;
    }
    return json::Object{{L"enabled", enabled}, {L"commands", std::move(list)}};
  }

  if (method == L"context.removeCommand" || method == L"context.toggleCommand" || method == L"context.moveCommand") {
    const std::int64_t idx = params.num(L"index", -1);
    auto commands = context::loadCommands();
    const bool enabled = context::commandsEnabled();
    if (idx < 0 || static_cast<size_t>(idx) >= commands.size())
      throw fn::Error{lang::text(L"右键菜单操作失败。")};
    const size_t pos = static_cast<size_t>(idx);
    if (method == L"context.removeCommand") {
      commands.erase(commands.begin() + static_cast<ptrdiff_t>(pos));
    } else if (method == L"context.toggleCommand") {
      commands[pos].enabled = !commands[pos].enabled;
    } else {
      const int dir = params.num(L"direction", 0) < 0 ? -1 : 1;
      const auto scene = parseSceneKey(params.str(L"scene", L"file"));
      const auto ext = normalizeExtension(params.str(L"extension"));
      auto sameScene = [&](const context::Command &cmd) {
        return cmd.scene == scene && (scene != context::Scene::Extension || normalizeExtension(cmd.extension) == ext);
      };
      std::vector<size_t> visible;
      for (size_t i = 0; i < commands.size(); ++i) {
        if (sameScene(commands[i])) visible.push_back(i);
      }
      const auto it = std::find(visible.begin(), visible.end(), pos);
      if (it == visible.end()) return json::Object{{L"ok", false}};
      const ptrdiff_t vIdx = it - visible.begin();
      const ptrdiff_t targetVIdx = vIdx + dir;
      if (targetVIdx < 0 || targetVIdx >= static_cast<ptrdiff_t>(visible.size()))
        return json::Object{{L"ok", false}};
      std::swap(commands[pos], commands[visible[size_t(targetVIdx)]]);
    }
    context::saveCommands(enabled, commands, quick::executable());
    json::Array list;
    for (size_t i = 0; i < commands.size(); ++i) list.push_back(impl_->serializeCommand(commands[i], i));
    {
      std::lock_guard lock(impl_->stateMutex);
      impl_->cachedCommands = std::move(commands);
      impl_->cachedCommandsEnabled = enabled;
    }
    return json::Object{{L"enabled", enabled}, {L"commands", std::move(list)}};
  }

  if (method == L"context.pickFile") {
    const auto kind = params.str(L"kind", L"program");
    const auto current = params.str(L"current");
    std::wstring picked;
    if (kind == L"folder") {
      picked = pickFolderDialog(impl_->host.window, lang::text(L"选择文件夹"), current);
    } else if (kind == L"icon") {
      if (auto val = ui::pickSystemIcon(impl_->host.window, current)) picked = *val;
    } else {
      picked = pickProgramDialog(impl_->host.window, current);
    }
    return json::Object{{L"cancelled", picked.empty()}, {L"path", picked}};
  }

  // Explorer Entries
  if (method == L"entries.list") {
    const auto surface = parseSurfaceKey(params.str(L"surface", L"thisPc"));
    const bool removedView = params.flag(L"removedView", false);
    return impl_->buildEntriesList(surface, removedView);
  }

  if (method == L"entries.setViewMode") {
    const DWORD value = params.flag(L"iconView") ? 1UL : 0UL;
    if (const auto err = RegSetKeyValueW(HKEY_CURRENT_USER, settingsKey, viewPreference, REG_DWORD, &value, sizeof(value)))
      fn::fail(L"文件夹入口操作失败。", err);
    return json::Object{{L"iconView", value != 0}};
  }

  if (method == L"entries.addFolder") {
    const auto surface = parseSurfaceKey(params.str(L"surface", L"thisPc"));
    const auto target = pickFolderDialog(impl_->host.window, lang::text(L"选择要添加的文件夹"));
    if (target.empty()) return json::Object{{L"cancelled", true}};
    const fn::fs::path folder(target);
    auto name = folder.filename();
    if (name.empty()) name = folder.parent_path().filename();
    if (name.empty()) name = folder.root_name();
    auto label = name.native();
    if (!label.empty() && label.back() == L':') label.pop_back();
    explorer_entries::addCustom(surface, label, target);
    explorer_entries::refreshOpen(surface);
    return impl_->buildEntriesList(surface, false);
  }

  if (method == L"entries.toggle" || method == L"entries.restore" ||
      method == L"entries.remove" || method == L"entries.recover") {
    const auto uid = params.str(L"uid");
    explorer_entries::Surface surface{};
    bool removedView = false;
    std::optional<EntryRow> targetRow;
    {
      std::lock_guard lock(impl_->stateMutex);
      surface = impl_->cachedSurface;
      removedView = impl_->cachedRemovedView;
      for (const auto &row : impl_->cachedEntries) {
        if (entryUid(row) == uid) {
          targetRow = row;
          break;
        }
      }
    }
    if (!targetRow) throw fn::Error{lang::text(L"文件夹入口操作失败。")};
    bool changed = false;
    std::visit([&](const auto &entry) {
      using T = std::decay_t<decltype(entry)>;
      if constexpr (std::is_same_v<T, explorer_entries::CustomEntry>) {
        if (method == L"entries.remove") {
          explorer_entries::removeCustom(entry);
          changed = true;
        }
      } else if constexpr (std::is_same_v<T, desktop_folder_links::Entry>) {
        if (method == L"entries.toggle" && entry.canChange) {
          desktop_folder_links::setHidden(entry, !entry.hidden);
          changed = true;
        } else if (method == L"entries.restore" && entry.canChange && entry.changed) {
          desktop_folder_links::restore(entry);
          changed = true;
        }
      } else if constexpr (std::is_same_v<T, explorer_entries::Entry>) {
        if (method == L"entries.remove" && surface == explorer_entries::Surface::ThisPc && entry.canChange && !removedView) {
          explorer_entries::setHidden(entry, true);
          explorer_entries::markRemoved(surface, entry.id, true);
          changed = true;
        } else if (method == L"entries.recover" && removedView && entry.canChange) {
          explorer_entries::setHidden(entry, false);
          explorer_entries::markRemoved(surface, entry.id, false);
          changed = true;
        } else if (method == L"entries.toggle" && entry.canChange && !removedView) {
          explorer_entries::setHidden(entry, !entry.hidden);
          changed = true;
        } else if (method == L"entries.restore" && entry.canChange && entry.changed) {
          explorer_entries::restore(entry);
          changed = true;
        }
        if (changed) explorer_entries::refreshOpen(entry);
      }
    }, *targetRow);
    if (changed && !std::holds_alternative<explorer_entries::Entry>(*targetRow)) {
      explorer_entries::refreshOpen(surface);
    }
    return impl_->buildEntriesList(surface, removedView);
  }

  // Preferences & Updates
  if (method == L"prefs.setTheme") {
    const auto mode = parseThemeMode(params.str(L"mode", L"system"));
    const auto s = navigation::readCoreSettings();
    navigation::applyCoreSettings(s.notes, s.action, s.preferred, s.quick, s.dialogs, mode, s.tabs, s.preferNewTab);
    if (impl_->host.window) ui::notifyThemeChanged();
    if (impl_->host.onThemeChanged) impl_->host.onThemeChanged(mode);
    return json::Object{{L"theme", themePayload()}, {L"settings", serializeCoreSettings(navigation::readCoreSettings())}};
  }

  if (method == L"prefs.setLanguage") {
    const auto raw = params.num(L"choice", 0);
    if (raw < 0 || raw > 2) throw fn::Error{lang::text(L"无法保存语言设置或模板。")};
    lang::select(static_cast<lang::Choice>(raw));
    navigation::refreshLanguageMenus();
    return json::Object{{L"language", languagePayload()}};
  }

  if (method == L"prefs.exportLanguage") {
    const auto path = pickLanguageFileDialog(impl_->host.window, false);
    if (path.empty()) return json::Object{{L"cancelled", true}};
    lang::exportFile(path);
    return json::Object{{L"cancelled", false}};
  }

  if (method == L"prefs.importLanguage") {
    const auto path = pickLanguageFileDialog(impl_->host.window, true);
    if (path.empty()) return json::Object{{L"cancelled", true}};
    try {
      lang::importFile(path);
    } catch (...) {
      throw fn::Error{lang::text(L"无法导入语言文件。请使用有效的 ShibaKit XML 语言模板。")};
    }
    navigation::refreshLanguageMenus();
    return json::Object{{L"cancelled", false}, {L"language", languagePayload()}};
  }

  if (method == L"prefs.setAutoUpdate") {
    const bool enabled = params.flag(L"enabled");
    navigation::setAutomaticUpdatesEnabled(enabled);
    if (enabled && impl_->host.window) startAutomaticUpdateIfDue();
    return serializeCoreSettings(navigation::readCoreSettings());
  }

  if (method == L"prefs.copyDiagnostics") {
    navigation::copyTextToClipboard(impl_->host.window, navigation::diagnostics());
    return json::Object{{L"ok", true}};
  }

  if (method == L"update.check") {
    if (!*app::updateRepository) {
      throw fn::Error{lang::text(L"此构建尚未配置 GitHub 更新源。请使用 GitHub Releases 发布的安装包。")};
    }
    impl_->runUpdateWork(true, false, false);
    return json::Object{{L"started", true}};
  }

  if (method == L"update.install") {
    impl_->runUpdateWork(false, true, false);
    return json::Object{{L"started", true}};
  }

  throw std::runtime_error("Unknown RPC method");
}

} // namespace settings_web
