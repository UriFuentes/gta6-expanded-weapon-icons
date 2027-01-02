#include <windows.h>

#include <chrono>
#include <thread>

#include "game/image.h"
#include "plugin/log.h"
#include "preview/preview.h"

namespace {

DWORD WINAPI worker(LPVOID) {
  using namespace std::chrono_literals;
  logLine("ExpandedWeaponIcons 0.6.0 loaded");
  const auto img = findTitleImage(120s);
  if (!img) {
    logLine("GTA VI 1.0.2.1 not found: mod idle");
    return 0;
  }
  // Other mods check the class tables when they start, a few seconds in. Let them go first.
  std::this_thread::sleep_for(20s);
  if (!imageMatches({reinterpret_cast<const std::byte*>(img->base), 0x400}, img->base)) {
    logLine("game image changed while loading: mod idle");
    return 0;
  }
  previewStart(*img);
  return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    // No loader-lock work: just start the worker and return.
    if (HANDLE h = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(h);
  }
  return TRUE;
}
