#include <windows.h>

#include <chrono>
#include <thread>

#include "game/image.h"
#include "game/mod.h"
#include "plugin/log.h"

namespace {

constexpr int kSnapshotKey = VK_F9;

bool gameHasFocus() {
  DWORD pid = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &pid);
  return pid == GetCurrentProcessId();
}

DWORD WINAPI worker(LPVOID) {
  using namespace std::chrono_literals;
  logLine("WeaponProbe 0.1.1 loaded (writes this log and snapshots, changes nothing on screen)");
  const auto img = findTitleImage(120s);
  if (!img) {
    logLine("GTA VI 1.0.2.1 not found: probe idle");
    return 0;
  }
  // Other mods check the class tables when they start, a few seconds in. Let them go first.
  std::this_thread::sleep_for(20s);
  if (!imageMatches({reinterpret_cast<const std::byte*>(img->base), 0x400}, img->base)) {
    logLine("game image changed while loading: probe idle");
    return 0;
  }
  if (!probeStart(*img)) return 0;
  bool wasDown = false;
  for (int i = 0;; ++i) {
    std::this_thread::sleep_for(50ms);
    const bool down = gameHasFocus() && (GetAsyncKeyState(kSnapshotKey) & 0x8000) != 0;
    const bool pressed = down && !wasDown;
    wasDown = down;
    if (pressed || i % 8 == 0) probeScan(pressed);
  }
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
