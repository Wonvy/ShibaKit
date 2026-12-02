#include "../src/language.h"
#include "../src/navigation.h"
#include "../src/navigation_internal.h"
#include "../src/navigation_registration.h"
#include "../src/quick_find_settings.h"
#include "../src/quick_folders.h"
#include "../src/settings_bridge.h"
#include "../src/settings_icons.h"
#include "../src/settings_json.h"
#include <objbase.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
int checks = 0;
void check(bool condition, const char *message) {
  ++checks;
  if (!condition) throw std::runtime_error(message);
}

struct IsolatedRegistry {
  HKEY real = nullptr;
  HKEY isolated = nullptr;
  std::wstring path;
  std::filesystem::path fakeInstallDir;

  IsolatedRegistry() {
    GUID token{};
    CoCreateGuid(&token);
    wchar_t guidText[40]{};
    StringFromGUID2(token, guidText, ARRAYSIZE(guidText));
    path = std::wstring(L"Software\\ShibaKitWebSettingsTests\\") + guidText;
    check(RegOpenCurrentUser(KEY_ALL_ACCESS, &real) == ERROR_SUCCESS &&
              RegCreateKeyExW(real, path.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &isolated, nullptr) == ERROR_SUCCESS &&
              RegOverridePredefKey(HKEY_CURRENT_USER, isolated) == ERROR_SUCCESS,
          "isolate HKCU registry");

    fakeInstallDir = std::filesystem::temp_directory_path() / (std::wstring(L"ShibaKit-WebSettingsTests-") + guidText);
    std::filesystem::create_directories(fakeInstallDir);
    {
      std::ofstream exeFile(fakeInstallDir / L"ShibaKit.exe", std::ios::binary);
      check(exeFile.good(), "create fake ShibaKit.exe");
    }
    const auto inprocKey = std::wstring(navreg::userKey) + L"\\InprocServer32";
    const auto dllPath = (fakeInstallDir / L"ShibaKitNavigation.dll").native();
    check(RegSetKeyValueW(HKEY_CURRENT_USER, inprocKey.c_str(), nullptr, REG_SZ, dllPath.c_str(),
                          static_cast<DWORD>((dllPath.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS,
          "register fake InprocServer32");
  }

  ~IsolatedRegistry() {
    RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
    if (isolated) RegCloseKey(isolated);
    if (real) {
      RegDeleteTreeW(real, path.c_str());
      RegCloseKey(real);
    }
    if (!fakeInstallDir.empty()) {
      std::error_code ec;
      std::filesystem::remove_all(fakeInstallDir, ec);
    }
  }
};

void testJsonCodec() {
  using namespace settings_web::json;
  Object root;
  root[L"boolT"] = true;
  root[L"boolF"] = false;
  root[L"nullV"] = nullptr;
  root[L"intV"] = -42;
  root[L"dblV"] = 3.25;
  root[L"text"] = L"你好\"Shiba\\Kit\n\t";
  root[L"arr"] = Array{1, L"two", Object{{L"nested", true}}};

  const Value original(std::move(root));
  const std::wstring encoded = stringify(original);
  const Value decoded = parse(encoded);
  check(decoded == original, "JSON round-trip preserves structure and CJK/escaped text");

  const Value unicodeEsc = parse(L"{\"emoji\":\"\\uD83D\\uDC36\",\"ok\":true}");
  check(unicodeEsc.flag(L"ok") && unicodeEsc.str(L"emoji").size() == 2,
        "JSON parses UTF-16 surrogate escapes");

  bool threw = false;
  try {
    (void)parse(L"{\"unterminated\": [1, 2");
  } catch (const std::exception &) {
    threw = true;
  }
  check(threw, "JSON parser rejects malformed input");
}

void testIconsAndTranslations() {
  SHSTOCKICONINFO stock{sizeof(stock)};
  check(SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_LARGEICON, &stock)) && stock.hIcon != nullptr,
        "obtain stock folder icon");
  const auto png = settings_web::encodeIconPng(stock.hIcon, 32);
  DestroyIcon(stock.hIcon);
  check(png.size() > 8 && png[0] == 0x89 && png[1] == 0x50 && png[2] == 0x4E && png[3] == 0x47,
        "WIC encodes HICON into valid PNG bytes");

  settings_web::IconStore store;
  store.put(L"test:1", png);
  check(store.contains(L"test:1") && store.get(L"test:1").value_or({}) == png, "IconStore stores and retrieves PNG");
  store.clearPrefix(L"test:");
  check(!store.contains(L"test:1"), "IconStore clears entries by prefix");

  lang::select(lang::Choice::Chinese);
  const auto zhMap = lang::translationsMap();
  check(!zhMap.empty() && zhMap.at(L"功能总览") == L"功能总览", "Chinese translationsMap matches source");
  lang::select(lang::Choice::English);
  const auto enMap = lang::translationsMap();
  check(enMap.at(L"功能总览") == lang::text(L"功能总览") && enMap.at(L"功能总览") == L"Features",
        "English translationsMap resolves English strings");
  lang::select(lang::Choice::Chinese);
}

void testBridgeRpc() {
  using namespace settings_web;
  IconStore icons;
  Host host;
  host.instance = GetModuleHandleW(nullptr);
  host.window = nullptr; // headless mode: no Shell/helper launches or UI dialogs
  host.icons = &icons;
  host.mica = true;

  Bridge bridge(host);
  const auto boot = bridge.handle(L"app.bootstrap", json::Object{}, navigation::SettingsPage::QuickFind);
  check(boot.str(L"initialPage") == L"quickFind" && boot.find(L"settings") != nullptr && boot.find(L"language") != nullptr,
        "app.bootstrap returns initialPage, settings and language catalog");

  const auto notesOn = bridge.handle(L"features.setNotes", json::Object{{L"enabled", true}});
  check(notesOn.flag(L"notes") && navigation::notesEnabled(), "features.setNotes enables notes in registry");

  const auto noteHidden = bridge.handle(L"features.setNoteCommand", json::Object{{L"op", 1}, {L"hidden", true}});
  check(noteHidden.find(L"noteHidden")->asArray()[1].asBool() && navigation::noteCommandHidden(1),
        "features.setNoteCommand persists command visibility");

  const auto dbl = bridge.handle(L"features.setDoubleClick",
                                 json::Object{{L"enabled", true}, {L"preferred", L"back"}});
  check(dbl.flag(L"doubleClickEnabled") && dbl.str(L"doubleClickPreferred") == L"back" &&
            navigation::configuredAction() == navigation::Action::Back,
        "features.setDoubleClick persists Back preference");

  const auto box = bridge.handle(L"features.saveBoxStyle", json::Object{
      {L"glass", false}, {L"shadow", true}, {L"radius", 16}, {L"shadowOpacity", 65}, {L"shadowBlur", 18}, {L"shadowOffset", 7}});
  const auto savedBox = box.find(L"boxStyle");
  check(savedBox && !savedBox->flag(L"glass") && savedBox->flag(L"shadow") && savedBox->num(L"radius") == 16 &&
            desktop_groups::configuredAppearance().radius == 16,
        "features.saveBoxStyle persists desktop box appearance");

  const auto qf = bridge.handle(L"features.saveQuickFind", json::Object{
      {L"boxes", false}, {L"lists", true}, {L"openFolders", false}, {L"openFiles", true}, {L"visibleRows", 11}});
  const auto qfObj = qf.find(L"quickFind");
  check(qfObj && !qfObj->flag(L"boxes") && qfObj->flag(L"openFiles") && qfObj->num(L"visibleRows") == 11 &&
            quick_find::settings().visibleRows == 11,
        "features.saveQuickFind persists quick find configuration");

  const auto qfOff = bridge.handle(L"features.setQuickFindMaster", json::Object{{L"enabled", false}});
  check(!qfOff.find(L"quickFind")->flag(L"enabled"), "features.setQuickFindMaster disables scopes");
  const auto qfRestored = bridge.handle(L"features.setQuickFindMaster", json::Object{{L"enabled", true}});
  check(qfRestored.find(L"quickFind")->flag(L"lists") && !qfRestored.find(L"quickFind")->flag(L"boxes"),
        "features.setQuickFindMaster restores saved scope mask");

  const auto themed = bridge.handle(L"prefs.setTheme", json::Object{{L"mode", L"dark"}});
  check(themed.find(L"theme")->flag(L"dark") && ui::configuredTheme() == ui::ThemeMode::Dark,
        "prefs.setTheme switches to dark mode");

  const auto langRes = bridge.handle(L"prefs.setLanguage", json::Object{{L"choice", 1}});
  check(langRes.find(L"language")->num(L"choice") == 1 && lang::settings().choice == lang::Choice::English,
        "prefs.setLanguage switches language");
  bridge.handle(L"prefs.setLanguage", json::Object{{L"choice", 0}});

  // Quick folders round-trip
  wchar_t tempDir[MAX_PATH]{};
  GetTempPathW(ARRAYSIZE(tempDir), tempDir);
  quick::visit(tempDir);
  const auto qList1 = bridge.handle(L"quick.list", json::Object{});
  check(!qList1.find(L"history")->asArray().empty(), "quick.list includes visited folder");
  const auto pinned = bridge.handle(L"quick.pinFromHistory", json::Object{{L"path", std::wstring(tempDir)}});
  check(pinned.find(L"pins")->asArray().size() == 1, "quick.pinFromHistory pins folder");
  const auto unpinned = bridge.handle(L"quick.removePin", json::Object{{L"path", std::wstring(tempDir)}});
  check(unpinned.find(L"pins")->asArray().empty(), "quick.removePin unpins folder");
  const auto cleared = bridge.handle(L"quick.clearHistory", json::Object{});
  check(cleared.find(L"history")->asArray().empty(), "quick.clearHistory clears history");

  // Context menu commands & extensions
  const auto exts = bridge.handle(L"context.extensions", json::Object{});
  check(exts.isObject() && exts.find(L"T") != nullptr, "context.extensions enumerates registry extensions");

  const auto preview = bridge.handle(L"context.previewCommand", json::Object{
      {L"mode", L"cmd"}, {L"arguments", L"echo {path}"}});
  check(preview.str(L"preview").find(L"cmd.exe") != std::wstring::npos,
        "context.previewCommand formats CMD preview");

  const auto savedCmd = bridge.handle(L"context.saveCommand", json::Object{
      {L"index", -1},
      {L"command", json::Object{
          {L"scene", L"file"}, {L"mode", L"cmd"}, {L"name", L"Echo Test"}, {L"arguments", L"echo {path}"}}}});
  check(savedCmd.find(L"commands")->asArray().size() == 1, "context.saveCommand adds custom command");
  const auto toggledCmd = bridge.handle(L"context.toggleCommand", json::Object{{L"index", 0}});
  check(!toggledCmd.find(L"commands")->asArray()[0].flag(L"enabled"), "context.toggleCommand toggles command");
  const auto removedCmd = bridge.handle(L"context.removeCommand", json::Object{{L"index", 0}});
  check(removedCmd.find(L"commands")->asArray().empty(), "context.removeCommand removes command");

  // Explorer entries list & view mode
  const auto entriesView = bridge.handle(L"entries.setViewMode", json::Object{{L"iconView", true}});
  check(entriesView.flag(L"iconView"), "entries.setViewMode persists icon view");
  const auto entries = bridge.handle(L"entries.list", json::Object{{L"surface", L"thisPc"}, {L"removedView", false}});
  check(entries.flag(L"iconView") && entries.find(L"items")->isArray(),
        "entries.list returns This PC items with persisted view mode");
}
} // namespace

int main() {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  int exitCode = 0;
  try {
    IsolatedRegistry reg;
    testJsonCodec();
    testIconsAndTranslations();
    testBridgeRpc();
    std::cout << "PASS " << checks << " web settings assertions\n";
  } catch (const fn::Error &e) {
    std::wcerr << L"FAIL " << checks << L": " << e.message << L"\n";
    exitCode = 1;
  } catch (const std::exception &e) {
    std::cerr << "FAIL " << checks << ": " << e.what() << "\n";
    exitCode = 1;
  }
  CoUninitialize();
  return exitCode;
}
