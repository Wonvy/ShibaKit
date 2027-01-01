// Desktop box clipboard, deletion, automation, backup and the public interface.
#include "desktop_groups_internal.h"
#include "runtime_guard.h"
#include <shlwapi.h>
#include <unordered_set>

namespace desktop_groups::detail {
namespace {
std::wstring lowerKey(std::wstring value) {
  for (auto &ch : value) ch = static_cast<wchar_t>(towlower(ch));
  return value;
}

bool isPathInGroups(std::span<const Group> groups, const std::wstring &candidate) {
  for (const auto &g : groups) {
    for (const auto &p : g.paths)
      if (samePath(p, candidate)) return true;
    for (const auto &t : g.tabs)
      for (const auto &p : t.paths)
        if (samePath(p, candidate)) return true;
  }
  return false;
}

bool allAsciiDigits(std::wstring_view value) {
  if (value.empty()) return false;
  for (const wchar_t ch : value) {
    if (ch < L'0' || ch > L'9') return false;
  }
  return true;
}

bool matchesStemWithCollision(std::wstring_view candidate, std::wstring_view stem) {
  if (candidate.empty() || stem.empty()) return false;
  if (candidate == stem) return true;
  if (candidate.size() <= stem.size() || !candidate.starts_with(stem)) return false;
  const auto suffix = candidate.substr(stem.size());
  if (suffix.size() >= 4 && suffix.starts_with(L" (") && suffix.back() == L')') {
    return allAsciiDigits(suffix.substr(2, suffix.size() - 3));
  }
  if (suffix.size() >= 2 && (suffix.front() == L'_' || suffix.front() == L'-')) {
    return allAsciiDigits(suffix.substr(1));
  }
  return false;
}

bool isStorageFileSettled(const std::wstring &path, DWORD attributes) {
  if (attributes & FILE_ATTRIBUTE_DIRECTORY) return true;
  const HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle != INVALID_HANDLE_VALUE) {
    CloseHandle(handle);
    return true;
  }
  if (GetLastError() != ERROR_SHARING_VIOLATION) return true;
  WIN32_FILE_ATTRIBUTE_DATA info{};
  if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info)) return false;
  FILETIME nowFt{};
  GetSystemTimeAsFileTime(&nowFt);
  const ULONGLONG nowTicks = (static_cast<ULONGLONG>(nowFt.dwHighDateTime) << 32) | nowFt.dwLowDateTime;
  const ULONGLONG writeTicks = (static_cast<ULONGLONG>(info.ftLastWriteTime.dwHighDateTime) << 32) |
                               info.ftLastWriteTime.dwLowDateTime;
  return nowTicks > writeTicks && (nowTicks - writeTicks) >= 20'000'000ULL;
}

struct ItemLocation {
  size_t group = 0;
  size_t tab = 0;
  size_t slot = SIZE_MAX;
};

std::optional<ItemLocation> findItemLocation(std::span<const Group> groups, const std::wstring &target) {
  if (target.empty()) return std::nullopt;
  for (size_t g = 0; g < groups.size(); ++g) {
    const auto &group = groups[g];
    if (group.folder.empty()) {
      for (size_t i = 0; i < group.paths.size(); ++i) {
        if (samePath(group.paths[i], target)) return ItemLocation{g, 0, i};
      }
    }
    for (size_t t = 0; t < group.tabs.size(); ++t) {
      if (!group.tabs[t].folder.empty()) continue;
      for (size_t i = 0; i < group.tabs[t].paths.size(); ++i) {
        if (samePath(group.tabs[t].paths[i], target)) return ItemLocation{g, t + 1, i};
      }
    }
  }
  return std::nullopt;
}
}

bool isTransientBoxStorageItem(const std::wstring &path, DWORD attributes) {
  if (path.empty() || attributes == INVALID_FILE_ATTRIBUTES) return true;
  if (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_TEMPORARY)) return true;
  const auto name = fn::fs::path(path).filename().wstring();
  if (name.empty() || name == L"." || name == L".." || samePath(name, L"desktop.ini")) return true;
  if (name.starts_with(L"~$") || name.starts_with(L".~lock.")) return true;
  const auto ext = fn::fs::path(name).extension().wstring();
  return !_wcsicmp(ext.c_str(), L".tmp") || !_wcsicmp(ext.c_str(), L".part") ||
         !_wcsicmp(ext.c_str(), L".partial") || !_wcsicmp(ext.c_str(), L".crdownload") ||
         !_wcsicmp(ext.c_str(), L".opdownload") || !_wcsicmp(ext.c_str(), L".download");
}

bool isArchivePath(const std::wstring &path) {
  if (path.empty()) return false;
  const auto ext = fn::fs::path(path).extension().wstring();
  if (ext.empty()) return false;
  static constexpr const wchar_t *archiveExtensions[] = {
      L".zip", L".rar", L".7z", L".tar", L".gz", L".tgz", L".bz2", L".tbz2",
      L".xz", L".txz", L".zst", L".tzst", L".cab", L".iso", L".lz", L".lzma",
      L".arj", L".lzh", L".zipx", L".001"};
  for (const auto *candidate : archiveExtensions) {
    if (!_wcsicmp(ext.c_str(), candidate)) return true;
  }
  return false;
}

bool matchesSourceAffinity(std::wstring_view candidateName, const std::wstring &sourcePath) {
  if (candidateName.empty() || sourcePath.empty()) return false;
  const auto cand = lowerKey(std::wstring(candidateName));
  const auto srcName = lowerKey(fn::fs::path(sourcePath).filename().wstring());
  if (cand.empty() || srcName.empty()) return false;

  std::vector<std::wstring> stems;
  const auto srcDot = srcName.rfind(L'.');
  const std::wstring srcExt = (srcDot != std::wstring::npos && srcDot > 0) ? srcName.substr(srcDot) : std::wstring{};
  if (srcDot != std::wstring::npos && srcDot > 0) {
    auto stem = srcName.substr(0, srcDot);
    stems.push_back(stem);
    if (stem.size() > 4 && stem.ends_with(L".tar")) {
      stems.push_back(stem.substr(0, stem.size() - 4));
    } else if (stem.size() > 4 && (stem.ends_with(L".zip") || stem.ends_with(L".rar"))) {
      stems.push_back(stem.substr(0, stem.size() - 4));
    } else if (stem.size() > 3 && stem.ends_with(L".7z")) {
      stems.push_back(stem.substr(0, stem.size() - 3));
    } else if (const auto partDot = stem.rfind(L'.'); partDot != std::wstring::npos && partDot > 0) {
      const std::wstring_view partSeg = std::wstring_view(stem).substr(partDot + 1);
      if (partSeg.size() > 4 && partSeg.starts_with(L"part") && allAsciiDigits(partSeg.substr(4))) {
        stems.push_back(stem.substr(0, partDot));
      }
    }
  } else {
    stems.push_back(srcName);
  }

  for (const auto &stem : stems) {
    if (matchesStemWithCollision(cand, stem)) return true;
  }
  if (const auto candDot = cand.rfind(L'.'); candDot != std::wstring::npos && candDot > 0) {
    const std::wstring candExt = cand.substr(candDot);
    if (candExt != srcExt) {
      const std::wstring_view candStem = std::wstring_view(cand).substr(0, candDot);
      for (const auto &stem : stems) {
        if (matchesStemWithCollision(candStem, stem)) return true;
      }
    }
  }
  return false;
}

void Desktop::recoverOrphanedBoxStorage() {
  for (const auto &item : listBoxStorageItems(roots)) {
    if (!isPathInGroups(groups, item)) restoreBoxItem(roots, item);
  }
}

void Desktop::closeStorageWatch() {
  if (storageWatch != INVALID_HANDLE_VALUE) {
    FindCloseChangeNotification(storageWatch);
    storageWatch = INVALID_HANDLE_VALUE;
  }
  watchedStorageDir.clear();
}

void Desktop::ensureStorageWatch() {
  const auto storageDir = boxStorageFolder(roots);
  if (storageDir.empty() || !PathIsDirectoryW(storageDir.c_str())) {
    closeStorageWatch();
    return;
  }
  if (storageWatch != INVALID_HANDLE_VALUE && samePath(watchedStorageDir, storageDir)) return;
  closeStorageWatch();
  storageWatch = FindFirstChangeNotificationW(
      storageDir.c_str(), FALSE,
      FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES);
  if (storageWatch != INVALID_HANDLE_VALUE) watchedStorageDir = storageDir;
}

void Desktop::recordStorageActivity(Panel &panel, std::vector<std::wstring> sourcePaths, size_t anchorSlot,
                                    const std::wstring &watchDir, bool isBoxStorage,
                                    std::vector<std::wstring> baselineEntries) {
  if (quitting || panel.folderView() || panel.index >= groups.size()) return;
  const ULONGLONG now = GetTickCount64();
  lastStorageTarget = LastStorageTarget{panel.window, panel.activeTab, panel.index, groups[panel.index].name};
  if (isBoxStorage) ensureStorageWatch();
  if (watchDir.empty()) return;

  StorageActivity activity;
  activity.panelWindow = panel.window;
  activity.tab = panel.activeTab;
  activity.anchorSlot = anchorSlot;
  activity.fallbackGroupIndex = panel.index;
  activity.fallbackGroupName = groups[panel.index].name;
  activity.sourcePaths = std::move(sourcePaths);
  activity.watchDir = watchDir;
  activity.isBoxStorage = isBoxStorage;
  activity.baselineEntries = std::move(baselineEntries);
  activity.startedAt = now;
  activity.lastActivityAt = now;
  storageActivities.push_back(std::move(activity));
  if (storageActivities.size() > 16) {
    storageActivities.erase(storageActivities.begin(),
                            storageActivities.begin() + static_cast<ptrdiff_t>(storageActivities.size() - 16));
  }
}

void Desktop::adjustStorageTargetForRemovedTab(HWND panelWindow, size_t removedTab) {
  std::erase_if(storageActivities, [&](const StorageActivity &act) {
    return act.panelWindow == panelWindow && act.tab == removedTab;
  });
  for (auto &act : storageActivities) {
    if (act.panelWindow == panelWindow && act.tab > removedTab) --act.tab;
  }
  if (lastStorageTarget && lastStorageTarget->panelWindow == panelWindow) {
    if (lastStorageTarget->tab == removedTab) lastStorageTarget.reset();
    else if (lastStorageTarget->tab > removedTab) --lastStorageTarget->tab;
  }
}

void Desktop::dropStorageTargetForDeletedGroup(HWND panelWindow, size_t deletedIndex) {
  std::erase_if(storageActivities, [&](const StorageActivity &act) {
    return act.panelWindow == panelWindow || act.fallbackGroupIndex == deletedIndex;
  });
  for (auto &act : storageActivities) {
    if (act.fallbackGroupIndex != SIZE_MAX && act.fallbackGroupIndex > deletedIndex) --act.fallbackGroupIndex;
  }
  if (lastStorageTarget) {
    if (lastStorageTarget->panelWindow == panelWindow || lastStorageTarget->fallbackGroupIndex == deletedIndex) {
      lastStorageTarget.reset();
    } else if (lastStorageTarget->fallbackGroupIndex != SIZE_MAX &&
               lastStorageTarget->fallbackGroupIndex > deletedIndex) {
      --lastStorageTarget->fallbackGroupIndex;
    }
  }
}

void Desktop::syncBoxStorageAdditions(bool forceScan) {
  if (editing || dragging || menuOpen || quitting || rebuilding || internalStorageOps > 0 ||
      inFlightTransfers->load() > 0) {
    return;
  }
  {
    std::lock_guard lock(completionQueue->mutex);
    if (!completionQueue->items.empty()) return;
  }

  const ULONGLONG now = GetTickCount64();
  constexpr ULONGLONG boxStorageActivityTtlMs = 5ULL * 60 * 1000;
  constexpr ULONGLONG directDesktopActivityTtlMs = 60ULL * 1000;
  std::erase_if(storageActivities, [&](const StorageActivity &act) {
    const ULONGLONG ttl = act.isBoxStorage ? boxStorageActivityTtlMs : directDesktopActivityTtlMs;
    return now > act.lastActivityAt && (now - act.lastActivityAt) > ttl;
  });

  const auto storageDir = boxStorageFolder(roots);
  const bool storageExists = !storageDir.empty() && PathIsDirectoryW(storageDir.c_str()) != FALSE;
  if (storageExists) {
    const bool hadWatch = storageWatch != INVALID_HANDLE_VALUE && samePath(watchedStorageDir, storageDir);
    ensureStorageWatch();
    if (!hadWatch && storageWatch != INVALID_HANDLE_VALUE) forceScan = true;
  } else {
    closeStorageWatch();
  }

  bool scanBoxStorage = storageExists && (forceScan || storageSyncRetryNeeded);
  if (storageExists && storageWatch != INVALID_HANDLE_VALUE) {
    for (int drain = 0; drain < 8 && WaitForSingleObject(storageWatch, 0) == WAIT_OBJECT_0; ++drain) {
      scanBoxStorage = true;
      if (!FindNextChangeNotification(storageWatch)) {
        closeStorageWatch();
        ensureStorageWatch();
        break;
      }
    }
  }

  const bool hasDirectDesktopActivities = std::any_of(storageActivities.begin(), storageActivities.end(),
      [](const StorageActivity &act) { return !act.isBoxStorage && !act.watchDir.empty(); });
  if (!scanBoxStorage && !hasDirectDesktopActivities) return;

  InternalStorageScope storageGuard(internalStorageOps);
  storageSyncRetryNeeded = false;

  auto changed = groups;
  const auto resolveManualFallback = [&](HWND panelWindow, size_t tab, size_t fallbackGroupIndex,
                                         const std::wstring &fallbackGroupName, size_t slotHint) -> std::optional<ItemLocation> {
    size_t groupIndex = SIZE_MAX;
    if (auto *p = panelForWindow(panelWindow); p && p->index < changed.size()) {
      groupIndex = p->index;
    } else if (fallbackGroupIndex < changed.size() && changed[fallbackGroupIndex].name == fallbackGroupName) {
      groupIndex = fallbackGroupIndex;
    }
    if (groupIndex == SIZE_MAX) return std::nullopt;
    if (tab <= changed[groupIndex].tabs.size() && folderForTab(changed[groupIndex], tab).empty()) {
      return ItemLocation{groupIndex, tab, slotHint};
    }
    if (changed[groupIndex].folder.empty()) return ItemLocation{groupIndex, 0, SIZE_MAX};
    return std::nullopt;
  };

  const auto resolveActivityTarget = [&](const StorageActivity &act) -> std::optional<ItemLocation> {
    if (!act.lastInsertedPath.empty()) {
      if (const auto loc = findItemLocation(changed, act.lastInsertedPath)) {
        return ItemLocation{loc->group, loc->tab, loc->slot + 1};
      }
    }
    for (const auto &src : act.sourcePaths) {
      if (const auto loc = findItemLocation(changed, src)) {
        return ItemLocation{loc->group, loc->tab, loc->slot + 1};
      }
    }
    return resolveManualFallback(act.panelWindow, act.tab, act.fallbackGroupIndex, act.fallbackGroupName, act.anchorSlot);
  };

  const auto chooseTargetForBoxStorage = [&](const std::wstring &candidateName,
                                             StorageActivity *&matchedActivity) -> std::optional<ItemLocation> {
    matchedActivity = nullptr;
    for (auto it = storageActivities.rbegin(); it != storageActivities.rend(); ++it) {
      if (!it->isBoxStorage) continue;
      const bool affinity = std::any_of(it->sourcePaths.begin(), it->sourcePaths.end(), [&](const std::wstring &src) {
        return matchesSourceAffinity(candidateName, src);
      });
      if (!affinity) continue;
      if (const auto loc = resolveActivityTarget(*it)) {
        matchedActivity = &(*it);
        return loc;
      }
    }
    for (auto it = storageActivities.rbegin(); it != storageActivities.rend(); ++it) {
      if (!it->isBoxStorage) continue;
      if (const auto loc = resolveActivityTarget(*it)) {
        matchedActivity = &(*it);
        return loc;
      }
    }
    if (lastStorageTarget) {
      if (const auto loc = resolveManualFallback(lastStorageTarget->panelWindow, lastStorageTarget->tab,
                                                 lastStorageTarget->fallbackGroupIndex,
                                                 lastStorageTarget->fallbackGroupName, SIZE_MAX)) {
        return loc;
      }
    }
    for (size_t g = 0; g < changed.size(); ++g) {
      if (changed[g].folder.empty()) return ItemLocation{g, 0, SIZE_MAX};
      for (size_t t = 0; t < changed[g].tabs.size(); ++t) {
        if (changed[g].tabs[t].folder.empty()) return ItemLocation{g, t + 1, SIZE_MAX};
      }
    }
    return std::nullopt;
  };

  struct AdoptedEntry {
    size_t group = 0;
    size_t tab = 0;
    std::wstring path;
  };
  std::vector<AdoptedEntry> adopted;

  const auto insertAdoptedPath = [&](const ItemLocation &target, const std::wstring &storedPath,
                                     StorageActivity *matchedActivity) -> bool {
    if (!addItem(changed, target.group, storedPath, target.tab)) return false;
    if (changed[target.group].sort == Sort::Manual && target.slot != SIZE_MAX) {
      auto &items = manualItems(changed[target.group], target.tab);
      if (!items.empty()) {
        const size_t from = items.size() - 1;
        const size_t to = std::min(target.slot, from);
        if (to < from) std::rotate(items.begin() + static_cast<ptrdiff_t>(to),
                                   items.begin() + static_cast<ptrdiff_t>(from),
                                   items.begin() + static_cast<ptrdiff_t>(from + 1));
      }
    }
    if (matchedActivity) {
      matchedActivity->lastInsertedPath = storedPath;
      matchedActivity->lastActivityAt = now;
    }
    adopted.push_back({target.group, target.tab, storedPath});
    return true;
  };

  if (scanBoxStorage) {
    struct Candidate {
      std::wstring path;
      std::wstring name;
      bool isDir = false;
    };
    std::vector<Candidate> candidates;
    for (const auto &item : listBoxStorageItems(roots)) {
      if (isPathInGroups(changed, item)) continue;
      const DWORD attrs = GetFileAttributesW(item.c_str());
      if (isTransientBoxStorageItem(item, attrs)) continue;
      if (!isStorageFileSettled(item, attrs)) {
        storageSyncRetryNeeded = true;
        continue;
      }
      candidates.push_back({item, fn::fs::path(item).filename().wstring(), (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0});
    }
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) {
      if (a.isDir != b.isDir) return a.isDir;
      const int cmp = StrCmpLogicalW(a.name.c_str(), b.name.c_str());
      return cmp != 0 ? cmp < 0 : a.path < b.path;
    });
    for (const auto &cand : candidates) {
      StorageActivity *matchedActivity = nullptr;
      const auto target = chooseTargetForBoxStorage(cand.name, matchedActivity);
      if (!target) {
        restoreBoxItem(roots, cand.path);
        continue;
      }
      insertAdoptedPath(*target, cand.path, matchedActivity);
    }
  }

  if (hasDirectDesktopActivities) {
    for (auto &act : storageActivities) {
      if (act.isBoxStorage || act.watchDir.empty()) continue;
      const bool hasArchiveSource = std::any_of(act.sourcePaths.begin(), act.sourcePaths.end(), isArchivePath);
      if (!hasArchiveSource) continue;
      if (!resolveActivityTarget(act)) continue;

      std::vector<std::pair<std::wstring, bool>> matchingDirect;
      std::error_code ec;
      const fn::fs::directory_iterator end;
      for (fn::fs::directory_iterator it(act.watchDir, ec); !ec && it != end; it.increment(ec)) {
        const auto full = quick::normalize(it->path().wstring());
        if (full.empty() || (!storageDir.empty() && samePath(full, storageDir)) || isPathInGroups(changed, full)) continue;
        if (std::any_of(act.baselineEntries.begin(), act.baselineEntries.end(),
                        [&](const std::wstring &base) { return samePath(base, full); })) {
          continue;
        }
        const DWORD attrs = GetFileAttributesW(full.c_str());
        if (isTransientBoxStorageItem(full, attrs)) continue;
        const auto name = it->path().filename().wstring();
        const bool affinity = std::any_of(act.sourcePaths.begin(), act.sourcePaths.end(), [&](const std::wstring &src) {
          return isArchivePath(src) && matchesSourceAffinity(name, src);
        });
        if (!affinity) continue;
        if (!isStorageFileSettled(full, attrs)) {
          storageSyncRetryNeeded = true;
          continue;
        }
        matchingDirect.push_back({full, (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0});
      }
      std::stable_sort(matchingDirect.begin(), matchingDirect.end(), [](const auto &a, const auto &b) {
        if (a.second != b.second) return a.second;
        return StrCmpLogicalW(a.first.c_str(), b.first.c_str()) < 0;
      });
      for (const auto &[full, isDir] : matchingDirect) {
        const auto target = resolveActivityTarget(act);
        if (!target) break;
        const auto stored = storeBoxItem(roots, full);
        if (stored.empty()) {
          storageSyncRetryNeeded = true;
          continue;
        }
        ensureStorageWatch();
        insertAdoptedPath(*target, stored, &act);
      }
    }
  }

  if (adopted.empty()) return;
  const size_t ownerGroup = adopted.front().group;
  const HWND targetOwner = (ownerGroup < panels.size() && panels[ownerGroup]) ? panels[ownerGroup]->window : window;
  if (!commit(std::move(changed), targetOwner, false)) return;
  for (size_t i = 0; i < panels.size() && i < groups.size(); ++i) {
    for (const auto &entry : adopted) {
      panels[i]->shellInfoCache.erase(entry.path);
      panels[i]->thumbnailCache.erase(entry.path);
    }
    panels[i]->refresh(groups[i]);
  }
  for (const auto &entry : adopted) {
    if (entry.group < panels.size() && panels[entry.group] && panels[entry.group]->activeTab == entry.tab) {
      addSettlePulse(*panels[entry.group], entry.path);
    }
  }
}

bool Desktop::assign(Panel &panel, std::span<const std::wstring> paths, POINT point, bool fromExplorer) {
  if (editing || quitting || panel.folderView()) return false;
  InternalStorageScope storageGuard(internalStorageOps);
  auto changed = groups;
  BoxFileMoves moves(roots, panel.window, paths.size());
  bool rejected = false, moveFailed = false, accepted = false, updated = false;
  const auto insertion = panel.insertion(point);
  auto &items = manualItems(changed[panel.index], panel.activeTab);
  const auto anchor = insertion.item >= 0 && static_cast<size_t>(insertion.item) < panel.displayed.size() &&
                      !isTransferToken(panel.displayed[insertion.item])
      ? std::find(items.begin(), items.end(), panel.displayed[insertion.item]) : items.end();
  size_t insertAt = static_cast<size_t>(anchor - items.begin()) + (anchor != items.end() && insertion.after);
  std::vector<std::wstring> seen;
  std::vector<std::wstring> pulseAdded;
  for (const auto &candidate : paths) {
    if (std::any_of(seen.begin(), seen.end(), [&](const auto &path) { return samePath(path, candidate); })) continue;
    seen.push_back(candidate);
    auto path = boxItem(candidate);
    if (path.empty()) {
      if (fromExplorer && enqueueAsyncTransferIntoPanel(panel, candidate, insertAt, true)) {
        ++insertAt;
        accepted = true;
        continue;
      }
      if (!fromExplorer && !isDesktopShellItem(candidate) &&
          GetFileAttributesW(candidate.c_str()) == INVALID_FILE_ATTRIBUTES) {
        continue;
      }
      rejected = true;
      continue;
    }
    bool movedFromDesktop = false;
    if (fromExplorer && !isDesktopShellItem(path) && boxStoredItem(roots, path).empty()) {
      const auto &stored = moves.transfer(path, true);
      if (stored.empty()) {
        if (enqueueAsyncTransferIntoPanel(panel, path, insertAt, true)) {
          ++insertAt;
          accepted = true;
          continue;
        }
        moveFailed = true;
        continue;
      }
      const auto updatePath = [&](std::vector<std::wstring> &entries) {
        std::erase_if(entries, [&](const auto &entry) { return samePath(entry, stored); });
        for (auto &entry : entries)
          if (samePath(entry, path)) entry = stored;
      };
      for (auto &group : changed) {
        updatePath(group.paths);
        for (auto &tab : group.tabs) updatePath(tab.paths);
      }
      path = stored;
      updated = true;
      movedFromDesktop = true;
    }
    const auto found = std::find_if(items.begin(), items.end(), [&](const auto &item) { return samePath(item, path); });
    const bool exists = found != items.end();
    const size_t from = exists ? static_cast<size_t>(found - items.begin()) : items.size();
    if (!exists && !addItem(changed, panel.index, path, panel.activeTab)) return false;
    accepted = true;
    updated |= !exists;
    if (!exists || movedFromDesktop) pulseAdded.push_back(path);
    if (groups[panel.index].sort != Sort::Manual) continue;
    const auto slot = std::min(insertAt, items.size() - (exists ? 0 : 1));
    const auto to = slot - (from < slot ? 1 : 0);
    if (from < to) std::rotate(items.begin() + from, items.begin() + from + 1, items.begin() + to + 1);
    if (to < from) std::rotate(items.begin() + to, items.begin() + from, items.begin() + from + 1);
    updated |= to != from;
    insertAt = to + 1;
  }
  if (rejected || moveFailed) PostMessageW(panel.window, rejectedMessage, moveFailed, 0);
  if (updated && !commit(std::move(changed), panel.window)) return false;
  moves.keep();
  ensureStorageWatch();
  if (!pulseAdded.empty()) {
    panel.refresh(groups[panel.index]);
    for (const auto &added : pulseAdded) addSettlePulse(panel, added);
  }
  return accepted;
}

bool Desktop::assignCopyOrLink(Panel &panel, std::span<const std::wstring> paths, POINT point, DWORD effect) {
  if (editing || quitting || panel.folderView() || paths.empty()) return false;
  if (effect != DROPEFFECT_LINK) {
    const auto insertion = panel.insertion(point);
    const auto &existing = manualItems(groups[panel.index], panel.activeTab);
    const auto anchor = insertion.item >= 0 && static_cast<size_t>(insertion.item) < panel.displayed.size() &&
                        !isTransferToken(panel.displayed[insertion.item])
        ? std::find(existing.begin(), existing.end(), panel.displayed[insertion.item]) : existing.end();
    size_t insertAt = static_cast<size_t>(anchor - existing.begin()) + (anchor != existing.end() && insertion.after);
    std::vector<std::wstring> immediatePaths;
    bool anyQueued = false;
    for (const auto &candidate : paths) {
      if (candidate.empty()) continue;
      if (isDesktopShellItem(candidate)) {
        immediatePaths.push_back(candidate);
      } else if (enqueueAsyncTransferIntoPanel(panel, candidate, insertAt, false)) {
        ++insertAt;
        anyQueued = true;
      }
    }
    if (!immediatePaths.empty()) anyQueued |= assign(panel, immediatePaths, point, false);
    return anyQueued;
  }

  struct TransferScope {
    bool &active;
    explicit TransferScope(bool &flag) : active(flag) { active = true; }
    ~TransferScope() { active = false; }
  } transfer(editing);

  std::vector<std::wstring> createdPaths;
  createdPaths.reserve(paths.size());
  for (const auto &candidate : paths) {
    if (candidate.empty()) continue;
    if (isDesktopShellItem(candidate)) {
      createdPaths.push_back(candidate);
      continue;
    }
    std::wstring stored = createBoxShortcut(roots, candidate);
    if (!stored.empty()) createdPaths.push_back(std::move(stored));
  }
  if (createdPaths.empty()) return false;
  return assign(panel, createdPaths, point, false);
}

void Desktop::copySelection(Panel &panel, bool cut) {
  if (quitting) return;
  const auto paths = panel.selectedResolvedPaths();
  if (paths.empty()) return;
  auto dataObject = createDragDataObject(panel.window, paths);
  if (!dataObject) return;
  const bool allVirtual = std::all_of(paths.begin(), paths.end(), isDesktopShellItem);
  const DWORD effect = (cut && !allVirtual) ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
  setDropEffect(dataObject.Get(), CFSTR_PREFERREDDROPEFFECT, effect);
  if (SUCCEEDED(OleSetClipboard(dataObject.Get()))) {
    cutPaths.clear();
    if (cut && !panel.folderView()) {
      for (const auto &p : paths) {
        if (!isDesktopShellItem(p)) cutPaths.push_back(p);
      }
    }
  }
}

void Desktop::pasteIntoPanel(Panel &panel) {
  if (editing || dragging || quitting) return;
  Microsoft::WRL::ComPtr<IDataObject> clipData;
  std::vector<std::wstring> paths;
  bool isMove = false;
  if (SUCCEEDED(OleGetClipboard(&clipData)) && clipData) {
    paths = desktopDropPaths(clipData.Get());
    if (paths.empty()) paths = desktopShellDropItems(clipData.Get());
    if (!paths.empty()) {
      const auto preferred = readDropEffect(clipData.Get(), CFSTR_PREFERREDDROPEFFECT);
      isMove = preferred && (*preferred & DROPEFFECT_MOVE) != 0 && (*preferred & DROPEFFECT_COPY) == 0;
    }
  }

  if (!paths.empty()) {
    clipData.Reset();
    if (panel.folderView()) {
      const auto targetFolder = panel.activeFolder();
      if (targetFolder.empty()) return;
      size_t slot = panel.orderedItems.size();
      bool anyQueued = false;
      for (const auto &p : paths) {
        if (enqueueAsyncTransferIntoPanel(panel, p, slot, isMove)) {
          ++slot;
          anyQueued = true;
        }
      }
      if (anyQueued && isMove) OleSetClipboard(nullptr);
      return;
    }

    if (!isMove) {
      assignCopyOrLink(panel, paths, {-1, -1}, DROPEFFECT_COPY);
      return;
    }

    if (assign(panel, paths, {-1, -1}, true)) {
      cutPaths.clear();
      OleSetClipboard(nullptr);
    }
    return;
  }
  clipData.Reset();

  if (!clipboardHasBitmap()) return;
  struct TransferScope {
    bool &active;
    explicit TransferScope(bool &flag) : active(flag) { active = true; }
    ~TransferScope() { active = false; }
  } scope(editing);

  const std::wstring prefix = lang::text(L"截图");
  if (panel.folderView()) {
    const auto saved = saveClipboardImageToFolder(panel.activeFolder(), prefix);
    if (saved.empty()) return;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    ULONGLONG mod = 0;
    DWORD attr = FILE_ATTRIBUTE_NORMAL;
    if (GetFileAttributesExW(saved.c_str(), GetFileExInfoStandard, &data)) {
      mod = (static_cast<ULONGLONG>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
      attr = data.dwFileAttributes;
    }
    panel.mappedItems.push_back({saved, mod, attr});
    panel.mappedResult = {};
    panel.refresh(groups[panel.index]);
    panel.selectAndRevealPath(saved, false);
    return;
  }

  InternalStorageScope storageGuard(internalStorageOps);
  const auto saved = saveClipboardImageToBox(roots, prefix);
  if (saved.empty()) return;
  ensureStorageWatch();
  auto changed = groups;
  if (addItem(changed, panel.index, saved, panel.activeTab) && commit(std::move(changed), panel.window, false)) {
    panel.refresh(groups[panel.index]);
    panel.selectAndRevealPath(saved, false);
  }
}

void Desktop::deleteSelection(Panel &panel, bool permanent) {
  if (editing || dragging || quitting) return;
  const auto paths = panel.selectedResolvedPaths();
  if (paths.empty()) return;

  std::vector<std::wstring> virtualItems;
  std::vector<std::wstring> fileItems;
  for (const auto &path : paths) {
    if (isDesktopShellItem(path)) virtualItems.push_back(path);
    else fileItems.push_back(path);
  }
  if (!virtualItems.empty() && !panel.folderView()) {
    ungroup(virtualItems, panel.window);
  }
  if (fileItems.empty() || quitting) return;

  struct PreDeleteSlot {
    std::wstring path;
    size_t slot = 0;
    bool isDir = false;
  };
  std::vector<PreDeleteSlot> preSlots;
  for (const auto &path : fileItems) {
    auto found = std::find_if(panel.orderedItems.begin(), panel.orderedItems.end(),
                              [&](const auto &item) { return samePath(item, path); });
    const size_t slot = found != panel.orderedItems.end()
                            ? static_cast<size_t>(found - panel.orderedItems.begin())
                            : panel.orderedItems.size();
    preSlots.push_back({path, slot, PathIsDirectoryW(path.c_str()) != FALSE});
  }

  {
    struct DeleteScope {
      bool &active;
      explicit DeleteScope(bool &flag) : active(flag) { active = true; }
      ~DeleteScope() { active = false; }
    } scope(editing);

    using ItemId = std::unique_ptr<void, decltype(&CoTaskMemFree)>;
    std::vector<ItemId> ownedIds;
    std::vector<PCIDLIST_ABSOLUTE> ids;
    ownedIds.reserve(fileItems.size());
    ids.reserve(fileItems.size());
    for (const auto &path : fileItems) {
      PIDLIST_ABSOLUTE id = nullptr;
      if (SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &id, 0, nullptr)) && id) {
        ownedIds.emplace_back(static_cast<void *>(id), CoTaskMemFree);
        ids.push_back(id);
      }
    }
    if (!ids.empty()) {
      Microsoft::WRL::ComPtr<IShellItemArray> shellItems;
      Microsoft::WRL::ComPtr<IFileOperation> op;
      if (SUCCEEDED(SHCreateShellItemArrayFromIDLists(static_cast<UINT>(ids.size()), ids.data(), &shellItems)) &&
          shellItems && SUCCEEDED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&op))) && op) {
        op->SetOwnerWindow(panel.window);
        op->SetOperationFlags(permanent ? FOF_WANTNUKEWARNING : FOF_ALLOWUNDO);
        if (SUCCEEDED(op->DeleteItems(shellItems.Get()))) {
          SetForegroundWindow(panel.window);
          op->PerformOperations();
        }
      }
    }
  }
  if (quitting) return;

  const auto wasDeleted = [&](const std::wstring &candidate) {
    return std::any_of(fileItems.begin(), fileItems.end(), [&](const std::wstring &deleted) {
      return samePath(candidate, deleted) &&
             GetFileAttributesW(deleted.c_str()) == INVALID_FILE_ATTRIBUTES &&
             GetLastError() == ERROR_FILE_NOT_FOUND;
    });
  };
  for (const auto &slotInfo : preSlots) {
    if (wasDeleted(slotInfo.path)) {
      addOutgoingFarewell(panel, slotInfo.path, slotInfo.slot, slotInfo.isDir);
    }
  }
  if (panel.folderView()) {
    std::erase_if(panel.mappedItems, [&](const Panel::MappedItem &entry) { return wasDeleted(entry.path); });
    panel.mappedResult = {};
    panel.refresh(groups[panel.index]);
    return;
  }
  auto changed = groups;
  bool removed = false;
  for (auto &group : changed) {
    removed |= std::erase_if(group.paths, wasDeleted) != 0;
    for (auto &tab : group.tabs) removed |= std::erase_if(tab.paths, wasDeleted) != 0;
  }
  if (removed) commit(std::move(changed), panel.window);
  else panel.refresh(groups[panel.index]);
}

void Desktop::createNewItemInPanel(Panel &panel, bool isFolder) {
  if (editing || dragging || quitting) return;
  struct CreateScope {
    bool &active;
    explicit CreateScope(bool &flag) : active(flag) { active = true; }
    ~CreateScope() { active = false; }
  } scope(editing);

  const std::wstring baseName = lang::text(isFolder ? L"新建文件夹" : L"新建文本文档");
  if (panel.folderView()) {
    const auto parent = panel.activeFolder();
    const auto created = isFolder ? createNewFolderIn(parent, baseName)
                                  : createNewTextFileIn(parent, baseName + L".txt");
    if (created.empty()) return;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    ULONGLONG mod = 0;
    DWORD attr = isFolder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    if (GetFileAttributesExW(created.c_str(), GetFileExInfoStandard, &data)) {
      mod = (static_cast<ULONGLONG>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
      attr = data.dwFileAttributes;
    }
    panel.mappedItems.push_back({created, mod, attr});
    panel.mappedResult = {};
    panel.refresh(groups[panel.index]);
    editing = false;
    panel.selectAndRevealPath(created, true);
    return;
  }

  InternalStorageScope storageGuard(internalStorageOps);
  const auto created = isFolder ? createNewFolderInBox(roots, baseName)
                                : createNewTextFileInBox(roots, baseName + L".txt");
  if (created.empty()) return;
  ensureStorageWatch();
  auto changed = groups;
  if (addItem(changed, panel.index, created, panel.activeTab) && commit(std::move(changed), panel.window, false)) {
    panel.refresh(groups[panel.index]);
    editing = false;
    panel.selectAndRevealPath(created, true);
  }
}

void Desktop::cleanupMovedCutItems() {
  if (editing || dragging || quitting) return;
  std::vector<std::wstring> gone;
  for (const auto &path : cutPaths) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
      gone.push_back(path);
  }
  if (!gone.empty()) {
    std::erase_if(cutPaths, [&](const std::wstring &p) {
      return std::any_of(gone.begin(), gone.end(), [&](const std::wstring &g) { return samePath(p, g); });
    });
  }

  const auto storageDir = boxStorageFolder(roots);
  const bool storageOnline = !storageDir.empty() && PathIsDirectoryW(storageDir.c_str());
  const bool personalOnline = !roots.empty() && !roots.front().empty() && PathIsDirectoryW(roots.front().c_str());

  const auto isDeletedLocalEntry = [&](const std::wstring &entry) {
    if (entry.empty() || isDesktopShellItem(entry)) return false;
    if (std::any_of(gone.begin(), gone.end(), [&](const std::wstring &g) { return samePath(entry, g); }))
      return true;
    const auto parent = fn::fs::path(entry).parent_path().native();
    const bool inLocalManagedDir = (storageOnline && samePath(parent, storageDir)) ||
                                   (personalOnline && samePath(parent, roots.front()));
    if (!inLocalManagedDir) return false;
    return GetFileAttributesW(entry.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
  };

  bool anyMissing = !gone.empty();
  if (!anyMissing) {
    for (const auto &group : groups) {
      if (std::any_of(group.paths.begin(), group.paths.end(), isDeletedLocalEntry)) { anyMissing = true; break; }
      for (const auto &tab : group.tabs) {
        if (std::any_of(tab.paths.begin(), tab.paths.end(), isDeletedLocalEntry)) { anyMissing = true; break; }
      }
      if (anyMissing) break;
    }
  }
  if (!anyMissing) return;

  auto changed = groups;
  bool removed = false;
  for (auto &group : changed) {
    removed |= std::erase_if(group.paths, isDeletedLocalEntry) != 0;
    for (auto &tab : group.tabs) removed |= std::erase_if(tab.paths, isDeletedLocalEntry) != 0;
  }
  if (removed) commit(std::move(changed), window);
}

void Desktop::applyAutoRules() {
  if (editing || dragging || menuOpen || quitting || roots.empty()) return;
  const bool hasAnyRule = std::any_of(groups.begin(), groups.end(), [](const Group &g) {
    return !g.autoRule.empty() && g.folder.empty();
  });
  if (!hasAnyRule) return;

  const auto personal = quick::normalize(roots.front());
  if (personal.empty() || PathIsNetworkPathW(personal.c_str())) return;
  const auto storageDir = boxStorageFolder(roots);

  FILETIME nowFt{};
  GetSystemTimeAsFileTime(&nowFt);
  const ULONGLONG nowTicks = (static_cast<ULONGLONG>(nowFt.dwHighDateTime) << 32) | nowFt.dwLowDateTime;

  std::unordered_set<std::wstring> groupedSet;
  for (const auto &g : groups) {
    for (const auto &p : g.paths) groupedSet.insert(lowerKey(p));
    for (const auto &t : g.tabs)
      for (const auto &p : t.paths) groupedSet.insert(lowerKey(p));
  }
  const auto isGrouped = [&](const std::wstring &candidate) {
    return groupedSet.contains(lowerKey(candidate));
  };

  struct Match { size_t groupIndex; std::wstring path; };
  std::vector<Match> matches;
  std::error_code ec;
  const fn::fs::directory_iterator end;
  for (fn::fs::directory_iterator it(personal, ec); !ec && it != end; it.increment(ec)) {
    const auto fullPath = quick::normalize(it->path().wstring());
    if (fullPath.empty() || samePath(fullPath, storageDir)) continue;
    const auto fileName = it->path().filename().wstring();
    if (fileName.empty() || samePath(fileName, L"desktop.ini") || fileName.starts_with(L"~$")) continue;
    const auto ext = it->path().extension().wstring();
    if (!_wcsicmp(ext.c_str(), L".crdownload") || !_wcsicmp(ext.c_str(), L".part") ||
        !_wcsicmp(ext.c_str(), L".partial") || !_wcsicmp(ext.c_str(), L".tmp") ||
        !_wcsicmp(ext.c_str(), L".opdownload") || !_wcsicmp(ext.c_str(), L".download")) continue;

    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(fullPath.c_str(), GetFileExInfoStandard, &info)) continue;
    if (info.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
    const ULONGLONG writeTicks = (static_cast<ULONGLONG>(info.ftLastWriteTime.dwHighDateTime) << 32) |
                                 info.ftLastWriteTime.dwLowDateTime;
    // Wait at least 1.5s after last write so active downloads/screenshots finish closing.
    if (nowTicks > writeTicks && nowTicks - writeTicks < 15'000'000ULL) continue;
    if (isGrouped(fullPath)) continue;

    const bool isShortcut = !_wcsicmp(ext.c_str(), L".lnk") || !_wcsicmp(ext.c_str(), L".url");
    for (size_t gi = 0; gi < groups.size(); ++gi) {
      const auto &g = groups[gi];
      if (g.autoRule.empty() || !g.folder.empty()) continue;
      if (isShortcut && !matchesAutoRule(L"x" + ext, g.autoRule)) {
        // Avoid sweeping desktop app shortcuts into keyword rules unless .lnk/.url is matched.
        std::wstring lowerRule = g.autoRule;
        std::transform(lowerRule.begin(), lowerRule.end(), lowerRule.begin(), ::towlower);
        if (lowerRule.find(L"lnk") == std::wstring::npos && lowerRule.find(L"url") == std::wstring::npos) continue;
      }
      if (matchesAutoRule(fileName, g.autoRule)) {
        matches.push_back({gi, fullPath});
        break;
      }
    }
  }

  if (matches.empty()) return;
  InternalStorageScope storageGuard(internalStorageOps);
  auto changed = groups;
  BoxFileMoves moves(roots, window, matches.size());
  bool anyAdded = false;
  for (const auto &m : matches) {
    const auto &stored = moves.transfer(m.path, true);
    if (stored.empty()) continue;
    if (addItem(changed, m.groupIndex, stored, 0)) anyAdded = true;
  }
  if (anyAdded && commit(std::move(changed), window)) {
    moves.keep();
    ensureStorageWatch();
  }
}

void Desktop::setAllBoxesHidden(bool hidden) {
  if (boxesHidden == hidden) return;
  boxesHidden = hidden;
  const DWORD value = hidden ? 1 : 0;
  RegSetKeyValueW(HKEY_CURRENT_USER, desktopSettings, L"DesktopGroupsHidden", REG_DWORD, &value, sizeof(value));
  for (const auto &panel : panels) {
    if (!IsWindow(panel->window)) continue;
    if (hidden) {
      panel->finishTitleEdit(true);
      panel->finishItemEdit(true);
      if (panel->gestureEdge) panel->finishGesture(false);
#ifdef SHIBAKIT_WINUI
      if (panel->hasSurface()) panel->surface->show(false);
#endif
      ShowWindow(panel->window, SW_HIDE);
      panel->updateShadow();
    } else {
#ifdef SHIBAKIT_WINUI
      if (!panel->dockHidden && panel->hasSurface()) panel->surface->show(true);
#endif
      panel->updateShadow();
    }
  }
  if (hidden) updateGlass();
  else lower();
}

bool Desktop::doubleClickHideEnabled() const {
  return appearanceValue(L"DesktopGroupsDoubleClickHide", 1) != 0;
}

void Desktop::toggleDoubleClickHide() {
  const DWORD next = doubleClickHideEnabled() ? 0 : 1;
  RegSetKeyValueW(HKEY_CURRENT_USER, desktopSettings, L"DesktopGroupsDoubleClickHide", REG_DWORD, &next, sizeof(next));
}

void Desktop::exportBackup(HWND owner) {
  if (editing || dragging || quitting) return;
  struct ExportScope {
    bool &active;
    explicit ExportScope(bool &flag) : active(flag) { active = true; }
    ~ExportScope() { active = false; }
  } scope(editing);

  Microsoft::WRL::ComPtr<IFileSaveDialog> dialog;
  if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))) || !dialog)
    return;
  FILEOPENDIALOGOPTIONS options{};
  if (SUCCEEDED(dialog->GetOptions(&options)))
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST);
  const COMDLG_FILTERSPEC filters[]{{L"JSON (*.json)", L"*.json"}};
  dialog->SetFileTypes(ARRAYSIZE(filters), filters);
  dialog->SetDefaultExtension(L"json");
  dialog->SetFileName(L"ShibaKit-Backup.json");
  dialog->SetTitle(lang::text(L"导出备份"));
  Microsoft::WRL::ComPtr<IShellItem> result;
  PWSTR raw = nullptr;
  if (FAILED(dialog->Show(owner)) || FAILED(dialog->GetResult(&result)) || !result ||
      FAILED(result->GetDisplayName(SIGDN_FILESYSPATH, &raw)) || !raw) return;
  const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(raw, CoTaskMemFree);
  try {
    exportDesktopBackup(raw);
    ui::message(owner, lang::text(L"备份已导出。"), lang::text(L"桌面盒子"), MB_OK | MB_ICONINFORMATION);
  } catch (const fn::Error &err) {
    report(owner, err.message.c_str());
  } catch (...) {
    report(owner, lang::text(L"无法导出备份。"));
  }
}

void Desktop::importBackup(HWND owner) {
  if (editing || dragging || quitting) return;
  Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
  PWSTR raw = nullptr;
  {
    struct ImportScope {
      bool &active;
      explicit ImportScope(bool &flag) : active(flag) { active = true; }
      ~ImportScope() { active = false; }
    } scope(editing);
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))) || !dialog)
      return;
    FILEOPENDIALOGOPTIONS options{};
    if (SUCCEEDED(dialog->GetOptions(&options)))
      dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
    const COMDLG_FILTERSPEC filters[]{{L"JSON (*.json)", L"*.json"}};
    dialog->SetFileTypes(ARRAYSIZE(filters), filters);
    dialog->SetTitle(lang::text(L"导入备份"));
    Microsoft::WRL::ComPtr<IShellItem> result;
    if (FAILED(dialog->Show(owner)) || FAILED(dialog->GetResult(&result)) || !result ||
        FAILED(result->GetDisplayName(SIGDN_FILESYSPATH, &raw)) || !raw) return;
  }
  const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(raw, CoTaskMemFree);
  if (quitting) return;
  try {
    InternalStorageScope storageGuard(internalStorageOps);
    auto layout = importDesktopBackup(raw);
    for (const auto &item : listBoxStorageItems(roots)) {
      if (!isPathInGroups(layout.groups, item)) restoreBoxItem(roots, item);
    }
    groups = std::move(layout.groups);
    storageActivities.clear();
    lastStorageTarget.reset();
    storageSyncRetryNeeded = false;
    closeStorageWatch();
    ensureStorageWatch();
    invalidateWallpaperBackdrop();
    theme.reset(ui::configuredTheme());
    if (!previewingAppearance) style = configuredAppearance();
    panels.clear();
    host = nullptr;
    if (boxesHidden) setAllBoxesHidden(false);
    ensureHost();
    lower();
    ui::message(owner, lang::text(L"备份已导入。"), lang::text(L"桌面盒子"), MB_OK | MB_ICONINFORMATION);
  } catch (const fn::Error &err) {
    report(owner, err.message.c_str());
  } catch (...) {
    report(owner, lang::text(L"无法导入备份。"));
  }
}

class DesktopBlankClickWatcher {
  static inline std::atomic<HWND> activeReceiver{nullptr};
  DWORD threadId = 0;
  std::thread worker;

  static LRESULT CALLBACK mouseProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && wParam == WM_LBUTTONDOWN && lParam) {
      const auto &info = *reinterpret_cast<const MSLLHOOKSTRUCT *>(lParam);
      if ((info.flags & LLMHF_INJECTED) == 0) {
        thread_local DWORD lastTime = 0;
        thread_local POINT lastPt{LONG_MIN, LONG_MIN};
        const DWORD maxDt = GetDoubleClickTime();
        const int maxDx = std::max(2, GetSystemMetrics(SM_CXDOUBLECLK) / 2);
        const int maxDy = std::max(2, GetSystemMetrics(SM_CYDOUBLECLK) / 2);
        if (lastTime != 0 && info.time - lastTime <= maxDt &&
            std::abs(info.pt.x - lastPt.x) <= maxDx &&
            std::abs(info.pt.y - lastPt.y) <= maxDy) {
          lastTime = 0;
          if (const HWND target = activeReceiver.load(std::memory_order_relaxed)) {
            PostMessageW(target, desktopDblClickMessage,
                         static_cast<WPARAM>(static_cast<INT_PTR>(info.pt.x)),
                         static_cast<LPARAM>(info.pt.y));
          }
        } else {
          lastTime = info.time ? info.time : 1;
          lastPt = info.pt;
        }
      }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
  }

public:
  explicit DesktopBlankClickWatcher(HWND receiverWnd) {
    activeReceiver.store(receiverWnd, std::memory_order_relaxed);
    std::promise<DWORD> ready;
    auto future = ready.get_future();
    worker = std::thread([p = std::move(ready)]() mutable {
      MSG msg{};
      PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
      const HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, mouseProc, GetModuleHandleW(nullptr), 0);
      p.set_value(GetCurrentThreadId());
      if (hook) {
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
          TranslateMessage(&msg);
          DispatchMessageW(&msg);
        }
        UnhookWindowsHookEx(hook);
      }
    });
    threadId = future.get();
  }

  ~DesktopBlankClickWatcher() {
    activeReceiver.store(nullptr, std::memory_order_relaxed);
    if (threadId) PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    if (worker.joinable()) worker.join();
  }
};

void Desktop::ensureHeaderTimer() {
  if (!headerTimerRunning && !quitting && !boxesHidden && IsWindow(window)) {
    headerTimerRunning = SetTimer(window, headerTimer, 70, nullptr) != 0;
  }
}

void Desktop::tickHeader() {
  if (quitting || boxesHidden || !IsWindow(host)) {
    if (headerTimerRunning && IsWindow(window)) {
      KillTimer(window, headerTimer);
      headerTimerRunning = false;
    }
    return;
  }
  POINT cursor{LONG_MIN, LONG_MIN};
  const bool hasCursor = GetCursorPos(&cursor) != FALSE;
  const auto now = GetTickCount64();
  const auto underPointer = hasCursor ? WindowFromPoint(cursor) : nullptr;
  bool keepRunning = false;
  for (const auto &panel : panels) {
    if (!IsWindow(panel->window)) continue;
    panel->tickDock(cursor, now);
    if (!panel->dockHidden) {
      const bool inside = insideDesktopWindow(panel->window, underPointer);
      panel->tickAutoCollapse(inside, now);
      panel->updateHeaderActions(cursor);
      panel->tickFolderHover(cursor, inside, now);
      const bool actionsActive =
#ifdef SHIBAKIT_WINUI
          panel->hasSurface() ? panel->headerActions :
#endif
          (panel->viewButtons[0] && IsWindowVisible(panel->viewButtons[0]) != FALSE);
      const bool dockCountingDown = panel->dockSide != DockSide::None && panel->dockHideAt != 0;
      const bool collapseCountingDown = groups[panel->index].autoCollapse &&
          !groups[panel->index].collapsed && !panel->autoCollapsed && panel->autoCollapseAt != 0;
      const bool hoverActive = panel->hoveredFolderRow >= 0 || panel->suppressedHoverRow >= 0;
      if (inside || actionsActive || dockCountingDown || collapseCountingDown || hoverActive) {
        keepRunning = true;
      }
    } else if (panel->dockTrigger && insideDesktopWindow(panel->dockTrigger, underPointer)) {
      keepRunning = true;
    }
  }
  if (!keepRunning && headerTimerRunning && IsWindow(window)) {
    KillTimer(window, headerTimer);
    headerTimerRunning = false;
  }
}

LRESULT CALLBACK Desktop::proc(HWND window, UINT message, WPARAM w, LPARAM l) {
  auto desktop = reinterpret_cast<Desktop *>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    desktop = static_cast<Desktop *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
    desktop->window = window;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(desktop));
  }
  if (!desktop) return DefWindowProcW(window, message, w, l);
  try {
    static const UINT seerReady = RegisterWindowMessageW(L"SEER_CORE_READY");
    if (seerReady && message == seerReady) {
      if (desktop->previewKeys) desktop->previewKeys->refresh();
      return 0;
    }
    if (message == desktop->taskbarCreated) {
      if (desktop->ensureHost()) desktop->lower();
      return 0;
    }
    if (const UINT preview = appearanceMessage(); preview && message == preview) {
      desktop->previewingAppearance = (w & previewEnabled) != 0;
      const auto radius = static_cast<DWORD>(w & previewRadiusMask);
      const auto opacity = static_cast<DWORD>((w >> 5) & previewOpacityMask);
      const auto shadowStyle = static_cast<DWORD>(l);
      desktop->setAppearance(desktop->previewingAppearance
          ? Appearance{(w & previewGlass) != 0, std::min<DWORD>(radius, 20),
                       std::clamp<DWORD>(opacity, 25, 100), (w & previewShadow) != 0,
                       std::min<DWORD>(LOBYTE(shadowStyle), 100),
                       std::clamp<DWORD>(HIBYTE(shadowStyle), 1, 32),
                       std::min<DWORD>(HIWORD(shadowStyle), 20)}
          : configuredAppearance());
      return 0;
    }
    const bool isThemeBroadcast =
        message == ui::themeChangedMessage() || message == WM_THEMECHANGED || message == WM_SYSCOLORCHANGE ||
        (message == WM_SETTINGCHANGE &&
         (w == SPI_SETDESKWALLPAPER || w == SPI_SETNONCLIENTMETRICS ||
          (l && (!_wcsicmp(reinterpret_cast<const wchar_t *>(l), L"ImmersiveColorSet") ||
                 !_wcsicmp(reinterpret_cast<const wchar_t *>(l), L"WindowsThemeElement")))));
    if (isThemeBroadcast) {
      invalidateWallpaperBackdrop();
      desktop->theme.reset(ui::configuredTheme());
      if (!desktop->previewingAppearance) desktop->style = configuredAppearance();
      for (const auto &panel : desktop->panels) {
        panel->applyTheme(desktop->theme.colors);
        panel->resize();
      }
      desktop->updateShadows();
      desktop->lower();
    }
    switch (message) {
    case WM_COPYDATA: {
      if (!l || desktop->quitting || !search::sameApplication(reinterpret_cast<HWND>(w))) return FALSE;
      const auto &data = *reinterpret_cast<const COPYDATASTRUCT *>(l);
      if (data.dwData != search::copyDataCommand || !data.lpData || !data.cbData ||
          data.cbData % sizeof(wchar_t) || data.cbData > search::requestLimit * sizeof(wchar_t)) return FALSE;
      auto entry = search::decode({static_cast<const wchar_t *>(data.lpData), data.cbData / sizeof(wchar_t)});
      if (!entry || !search::matches(desktop->groups, *entry)) return FALSE;
      desktop->pendingSearch = std::move(entry);
      desktop->searchDeadline = GetTickCount64() + 5000;
      if (!PostMessageW(window, locateSearchMessage, 0, 0)) { desktop->pendingSearch.reset(); return FALSE; }
      return TRUE;
    }
    case locateSearchMessage:
      desktop->locateSearch();
      return 0;
    case transferDoneMessage:
      desktop->handleCompletedTransfers();
      return 0;
    case previewSelectedMessage:
      if (desktop->previewKeys) {
        if (const auto path = desktop->previewKeys->take()) previewDesktopItem(*path);
      }
      return 0;
    case desktopDblClickMessage: {
      if (desktop->quitting || desktop->editing || desktop->dragging || desktop->menuOpen ||
          !desktop->doubleClickHideEnabled() || !IsWindow(desktop->host)) return 0;
      const POINT pt{static_cast<LONG>(static_cast<INT_PTR>(w)), static_cast<LONG>(l)};
      if (!desktop->panelAt(pt) && quick::detail::blankSurface(desktop->host, pt)) {
        desktop->setAllBoxesHidden(!desktop->boxesHidden);
      }
      return 0;
    }
    case WM_TIMER:
      if (desktop->rebuilding) return 0;
      if (w == transferTimer) {
        desktop->tickTransfers();
        return 0;
      }
      if (w == headerTimer) {
        desktop->tickHeader();
        return 0;
      }
      if (!enabled()) PostMessageW(window, WM_CLOSE, 0, 0);
      else {
        if (!desktop->ensureHost()) return 0;
        const bool externalPointerDrag = !desktop->dragging &&
            !std::any_of(desktop->panels.begin(), desktop->panels.end(),
                         [](const auto &panel) { return panel->movingOrSizing; }) &&
            ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0;
        if (!externalPointerDrag) desktop->lower();
        if (!desktop->headerTimerRunning && !desktop->boxesHidden) {
          POINT cursor{};
          if (GetCursorPos(&cursor)) {
            const HWND under = WindowFromPoint(cursor);
            if (std::any_of(desktop->panels.begin(), desktop->panels.end(),
                            [under](const auto &p) { return insideDesktopWindow(p->window, under); })) {
              desktop->ensureHeaderTimer();
              desktop->tickHeader();
            }
          }
        }
        if (std::any_of(desktop->panels.begin(), desktop->panels.end(),
                        [](const auto &panel) { return panel->movingOrSizing; })) return 0;
        for (const auto &panel : desktop->panels) panel->applyThumbnails();
        desktop->locateSearch();
        const auto now = GetTickCount64();
        if (!desktop->editing && !desktop->dragging && !desktop->menuOpen) {
          if (!desktop->cutPaths.empty()) desktop->cleanupMovedCutItems();
          desktop->syncBoxStorageAdditions();
          for (const auto &panel : desktop->panels) {
            if (panel->movingOrSizing || !panel->folderView() || panel->collapsed()) continue;
            const bool ready = panel->mappedResult.valid() &&
                panel->mappedResult.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
            const bool changed = !panel->mappedResult.valid() && panel->mappedWatch != INVALID_HANDLE_VALUE &&
                WaitForSingleObject(panel->mappedWatch, 0) == WAIT_OBJECT_0;
            if (ready || changed) panel->refresh(desktop->groups[panel->index]);
          }
        }
        if (!desktop->editing && !desktop->dragging && !desktop->menuOpen &&
            now - desktop->lastFolderRefresh > 2000) {
          desktop->lastFolderRefresh = now;
          quick::ensureHelperRunning();
          for (const auto &panel : desktop->panels)
            if (!panel->movingOrSizing && panel->folderView() && !panel->collapsed())
              panel->refresh(desktop->groups[panel->index]);
          desktop->cleanupMovedCutItems();
          desktop->syncBoxStorageAdditions();
          desktop->applyAutoRules();
        }
      }
      return 0;
    case WM_DISPLAYCHANGE:
      if (desktop->rebuilding) return 0;
      invalidateWallpaperBackdrop();
      for (const auto &panel : desktop->panels)
        if (panel->gestureEdge) panel->finishGesture(false);
      for (const auto &panel : desktop->panels) {
        panel->setDockSide(DockSide::None);
        panel->place(resolvedGroupBounds(desktop->groups[panel->index]));
        panel->setCollapsed();
        RedrawWindow(panel->window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
      }
      desktop->updateShadows();
      desktop->lower();
      return 0;
    case refreshMessage:
      if (desktop->rebuilding) return 0;
      for (size_t i = 0; i < desktop->panels.size(); ++i) desktop->panels[i]->refresh(desktop->groups[i]);
      return 0;
    case manageMessage:
      if (!desktop->quitting && IsWindowEnabled(window) && desktop->ensureHost()) desktop->manage();
      return 0;
    case WM_COMMAND:
      if (!desktop->quitting) {
        switch (static_cast<Command>(LOWORD(w))) {
        case ToggleHideAllBoxes: desktop->setAllBoxesHidden(!desktop->boxesHidden); break;
        case ToggleDoubleClickHide: desktop->toggleDoubleClickHide(); break;
        case ExportBackup: desktop->exportBackup(window); break;
        case ImportBackup: desktop->importBackup(window); break;
        default: break;
        }
      }
      return 0;
    case createMessage: {
      if (!desktop->ensureHost()) return 0;
      POINT point{static_cast<LONG>(static_cast<INT_PTR>(w)), static_cast<LONG>(l)};
      desktop->createBox(point, window);
      return 0;
    }
    case WM_CLOSE:
      desktop->quitting = true;
      EndMenu();
      EnumThreadWindows(GetCurrentThreadId(), [](HWND candidate, LPARAM) -> BOOL {
        wchar_t name[16]{};
        GetClassNameW(candidate, name, ARRAYSIZE(name));
        if (wcscmp(name, L"#32770") == 0) PostMessageW(candidate, WM_CLOSE, 0, 0);
        return TRUE;
      }, 0);
      PostQuitMessage(0);
      return 0;
    case WM_NCDESTROY:
      desktop->window = nullptr;
      break;
    }
  } catch (...) {
    report(window, lang::text(L"无法打开桌面盒子。"));
    return 0;
  }
  return DefWindowProcW(window, message, w, l);
}
}  // namespace desktop_groups::detail

namespace desktop_groups {
using namespace detail;


Appearance configuredAppearance() {
  const Appearance defaults;
  const bool glass = appearanceValue(L"DesktopGroupsGlass", defaults.glass) != 0;
  return {glass, std::min<DWORD>(20, appearanceValue(L"DesktopGroupsRadius", defaults.radius)),
          std::clamp<DWORD>(appearanceValue(L"DesktopGroupsOpacity", defaults.opacity), 25, 100),
          appearanceValue(L"DesktopGroupsShadow", defaults.shadow) != 0,
          std::min<DWORD>(100, appearanceValue(L"DesktopGroupsShadowOpacity", defaults.shadowOpacity)),
          std::clamp<DWORD>(appearanceValue(L"DesktopGroupsShadowBlur", defaults.shadowBlur), 1, 32),
          std::min<DWORD>(20, appearanceValue(L"DesktopGroupsShadowOffset", defaults.shadowOffset))};
}

void previewAppearance(const Appearance &appearance) {
  if (const auto window = receiver()) {
    const WPARAM style = previewEnabled | std::min<DWORD>(appearance.radius, 20) |
        (std::clamp<DWORD>(appearance.opacity, 25, 100) << 5) |
        (appearance.glass ? previewGlass : 0) | (appearance.shadow ? previewShadow : 0);
    const auto shadow = MAKELPARAM(MAKEWORD(std::min<DWORD>(appearance.shadowOpacity, 100),
                                          std::clamp<DWORD>(appearance.shadowBlur, 1, 32)),
                                  std::min<DWORD>(appearance.shadowOffset, 20));
    if (const UINT message = appearanceMessage()) PostMessageW(window, message, style, shadow);
  }
}

void restoreAppearance() {
  if (const auto window = receiver()) {
    if (const UINT message = appearanceMessage()) PostMessageW(window, message, 0, 0);
  }
}

bool enabled() {
  DWORD value = 0, bytes = sizeof(value);
  return RegGetValueW(HKEY_CURRENT_USER, L"Software\\ShibaKit", L"DesktopGroupsEnabled", RRF_RT_REG_DWORD,
                      nullptr, &value, &bytes) == ERROR_SUCCESS && value == 1;
}

bool stop() {
  const auto removed = startup({});
  const auto menuRemoved = configureDesktopMenu({});
  const auto stopped = stopProcess();
  const auto roots = desktopRoots();
  std::vector<std::pair<std::wstring, std::wstring>> moved;
  restoreAllBoxStorage(roots, &moved);
  if (!moved.empty()) {
    try {
      auto layout = readLayout();
      const auto wasMoved = [&](const std::wstring &p) {
        return std::any_of(moved.begin(), moved.end(), [&](const auto &m) { return samePath(m.first, p); });
      };
      bool changed = false;
      for (auto &g : layout.groups) {
        changed |= std::erase_if(g.paths, wasMoved) != 0;
        for (auto &t : g.tabs) changed |= std::erase_if(t.paths, wasMoved) != 0;
      }
      if (changed) saveLayout(layout);
    } catch (...) {}
  }
  return stopped && restoreDesktopIcons() && removed && menuRemoved;
}

bool sync(const std::wstring &installedExecutable) {
  if (!enabled()) return stop();
  try {
    const auto context = desktopLaunchContext();
    if (context.mode == DesktopLaunchMode::Unavailable) return false;
    const auto exe = installedExecutable.empty() ? quick::executable() : installedExecutable;
    if (!startup(exe) || !configureDesktopMenu(exe)) return false;
    const auto running = receiver();
    if (running && (!installedExecutable.empty() || GetPropW(running, legacyManagedIconsProperty) ||
                    (context.mode == DesktopLaunchMode::Explorer &&
                     desktopReceiverStatus(running, context) == DesktopReceiverStatus::Elevated)) &&
        !stopProcess(running)) return false;
    const auto window = receiver();
    return window ? receiverReady(window, context) : launch(exe, L"--desktop-groups", context, true);
  } catch (...) {
    return false;
  }
}

bool showManager() {
  if (!enabled()) return false;
  try {
    const auto context = desktopLaunchContext();
    if (auto window = receiver()) {
      const auto status = desktopReceiverStatus(window, context);
      if (status == DesktopReceiverStatus::Compatible) return notifyManager(window);
      if (status != DesktopReceiverStatus::Elevated || context.mode != DesktopLaunchMode::Explorer ||
          !stopProcess(window)) return false;
    }
    return launch(quick::executable(), L"--desktop-groups-manage", context, false);
  } catch (...) {
    return false;
  }
}

int run(HINSTANCE instance, bool manage, bool create, bool delegated) {
  POINT creationPoint{};
  if (create) GetCursorPos(&creationPoint);
  if (!enabled()) return 0;
  // A box must run at the desktop's integrity level to receive its OLE drags.
  const auto context = desktopLaunchContext();
  if (context.mode != DesktopLaunchMode::Direct) {
    try {
      if (context.mode == DesktopLaunchMode::Explorer && !delegated) {
        const auto window = receiver();
        if (desktopReceiverStatus(window, context) != DesktopReceiverStatus::Elevated || stopProcess(window)) {
          const auto arguments = create ? L"--desktop-groups-create" :
                                manage ? L"--desktop-groups-manage" : L"--desktop-groups";
          if (launch(fn::modulePath().native(), arguments, context, !manage && !create)) return 0;
        }
      }
    } catch (...) {}
    if (manage || create) report(nullptr, lang::text(L"无法打开桌面盒子。"));
    return 1;
  }
  const auto mutex = CreateMutexW(nullptr, FALSE, mutexName);
  if (!mutex) return 1;
  DWORD status = WaitForSingleObject(mutex, 0);
  if (status == WAIT_TIMEOUT && (manage || create)) {
    for (int i = 0; i < 40 && status == WAIT_TIMEOUT; ++i) {
      if (auto window = receiver(); window && notifyManager(window, create ? createMessage : manageMessage, creationPoint)) break;
      status = WaitForSingleObject(mutex, 50);
    }
  }
  int result = 0;
  if (status == WAIT_OBJECT_0 || status == WAIT_ABANDONED) {
    if (enabled() && SUCCEEDED(OleInitialize(nullptr))) {
      try {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        WNDCLASSW panel{};
        panel.lpfnWndProc = Panel::proc;
        panel.hInstance = instance;
        panel.lpszClassName = panelClass;
        panel.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        WNDCLASSW manager = panel;
        manager.lpfnWndProc = Desktop::proc;
        manager.lpszClassName = receiverClass;
        panel.style = CS_DBLCLKS;
        if (!RegisterClassW(&panel) || !RegisterClassW(&manager) || !ensurePanelListClass(instance)) throw 0;
#ifdef SHIBAKIT_WINUI
        winui::Runtime xaml;
#endif
        Desktop desktop(instance);
#ifdef SHIBAKIT_WINUI
        desktop.useWinui = xaml.available();
#endif
        if (!CreateWindowExW(WS_EX_TOOLWINDOW, receiverClass, L"", WS_POPUP, 0, 0, 0, 0,
                             nullptr, nullptr, instance, &desktop)) throw 0;
        // The Shell owns clipping and global stacking. Recover child windows
        // only when Explorer recreates its desktop view.
        restoreDesktopIcons();
        desktop.ensureHost();
        desktop.previewKeys = std::make_unique<PreviewKeys>(desktop.window, previewSelectedMessage,
            [&desktop] { return desktop.previewTarget(); });
        DesktopBlankClickWatcher blankClickWatcher(desktop.window);
        if (!SetTimer(desktop.window, 1, 400, nullptr)) throw 0;
        desktop.ensureHeaderTimer();
        if (!SetPropW(desktop.window, readyProperty, reinterpret_cast<HANDLE>(1))) throw 0;
        if (manage) PostMessageW(desktop.window, manageMessage, 0, 0);
        if (create) PostMessageW(desktop.window, createMessage,
                                 static_cast<WPARAM>(static_cast<INT_PTR>(creationPoint.x)), creationPoint.y);
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
#ifdef SHIBAKIT_WINUI
          if (xaml.preTranslate(message)) continue;
#endif
          TranslateMessage(&message);
          DispatchMessageW(&message);
        }
      } catch (const fn::Error &error) {
        guard::log(L"桌面盒子运行失败：" + error.message);
        if (manage || create) report(nullptr, error.message.c_str());
        result = 1;
      } catch (...) {
        guard::log(L"桌面盒子运行出现未知异常");
        if (manage) report(nullptr, lang::text(L"无法打开桌面盒子。"));
        result = 1;
      }
      OleFlushClipboard();
      OleUninitialize();
    } else if (enabled()) {
      if (manage) report(nullptr, lang::text(L"无法打开桌面盒子。"));
      result = 1;
    }
    ReleaseMutex(mutex);
  }
  CloseHandle(mutex);
  return result;
}
}
