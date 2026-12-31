#include "startup.h"

#include <windows.h>

#include <cstddef>
#include <cwchar>
#include <string>

#include "config.h"
#include "features.h"
#include "log.h"
#include "menuoptions.h"
#include "unittypes.h"

namespace uhc {

std::wstring ExeFolder() {
  wchar_t exe[MAX_PATH];
  const DWORD len = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  if (len == 0 || len == MAX_PATH) {
    return {};
  }
  std::wstring path(exe, len);
  path.resize(path.find_last_of(L'\\') + 1);
  return path;
}

namespace {

// Make the exe's folder the working directory before anything else, so a mod starts
// the same way from any shortcut or launcher (with ignoreRegistryPath, the game then reads its
// data from that folder). Mods rely on this, so keep it.
void UseExeFolderAsWorkingDirectory() {
  const std::wstring folder = ExeFolder();
  if (!folder.empty() && SetCurrentDirectoryW(folder.c_str())) {
    Log(L"UHCMain: working directory %ls", folder.c_str());
  } else {
    Log(L"UHCMain: cannot make the exe's folder the working directory (error %lu)", GetLastError());
  }
}

// The loader's UHC.dll reads the cfg the exe names at 0xC65083 (dllmain.cpp): Startup\uhc.cfg in the patcher's exe,
// another file in a mod whose exe names its own. A Startup\uhc.cfg left beside such an exe is read by no UHC.dll,
// and its keys silently do nothing, so both builds say so. The stock exe (dinput8.dll with no loader) holds no
// name there.
void NoteUnreadUhcCfg() {
  constexpr std::size_t kMax = 21;  // the loader's field, as in dllmain.cpp
  const auto* named = reinterpret_cast<const wchar_t*>(0x00C65083);
  const std::size_t len = wcsnlen_s(named, kMax);
  if (len < 5 || len >= kMax) {
    return;
  }
  const std::wstring loaderCfg(named, len);
  if (_wcsicmp(loaderCfg.c_str() + len - 4, L".cfg") != 0 || _wcsicmp(loaderCfg.c_str(), L"Startup\\uhc.cfg") == 0) {
    return;
  }
  const std::wstring unread = ExeFolder() + L"Startup\\uhc.cfg";
  if (GetFileAttributesW(unread.c_str()) == INVALID_FILE_ATTRIBUTES) {
    return;
  }
  Log(L"note: %ls is not read: this exe's loader gives its UHC.dll %ls, so that DLL's keys go there", unread.c_str(),
      loaderCfg.c_str());
}

}  // namespace

void ApplyFeatures(const std::wstring& path) {
  UseExeFolderAsWorkingDirectory();
  Config config;
  if (!config.Load(path)) {
    Log(L"UHCMain: cannot read %ls (error %lu); no features applied", path.c_str(), GetLastError());
    return;
  }
  Log(L"UHCMain: %ls, %zu keys", path.c_str(), config.entries().size());
  NoteUnreadUhcCfg();
  // menuOptions: the keys that follow the options menu are kept, added or removed by the stored choice first, so
  // every key below sees only the cfg it applies with.
  ApplyMenuSwitches(config);

  int applied = 0;
  int failed = 0;
  for (const Feature& feature : kFeatures) {
    switch (feature.apply(config)) {
      case Outcome::kApplied:
        ++applied;
        Log(L"%hs: applied", feature.name);
        break;
      case Outcome::kFailed:
        ++failed;
        Log(L"%hs: FAILED", feature.name);
        break;
      case Outcome::kNotConfigured:
        break;
    }
  }
  // The features tell one match from the next by the number of data loads too (worldref.h).
  if (applied > 0 && !CountDatabaseLoads()) {
    Log(L"note: the data loads are not counted; a match started over another may keep something of it");
  }
  for (const auto& [key, lines] : config.entries()) {
    bool handled = false;
    for (const char* known : kHandledKeys) {
      handled = handled || key == known;
    }
    if (!handled) {
      Log(L"%hs: not implemented yet; ignored", key.c_str());
    }
  }
#ifndef UHC_ENGINE_EXT
  // Read by dinput8.dll in its DllMain (engineext.cpp); the loader's UHC.dll runs too late for it.
  if (config.Has("preloaddll")) {
    Log(L"preloadDll: only dinput8.dll reads it, from engine-ext.cfg; ignored");
  }
#endif
  Log(L"UHCMain: %d applied, %d failed", applied, failed);
}

}  // namespace uhc
