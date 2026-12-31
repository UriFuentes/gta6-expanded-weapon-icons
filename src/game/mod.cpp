#include "game/mod.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>

#include "game/addresses.h"
#include "game/entry_check.h"
#include "game/guns.h"
#include "game/safe_mem.h"
#include "game/ui_scan.h"
#include "plugin/log.h"

namespace {

using TickFn = void (*)(void*);
using RenderFn = std::uintptr_t (*)(void*, void*, void*, void*);

constexpr std::uint64_t kGunsEveryMs = 1000;
constexpr std::size_t kMaxRoots = 64;

std::uintptr_t gBase = 0;
std::atomic<TickFn> gTick{nullptr};
std::atomic<RenderFn> gRender[3]{};
std::optional<GunReader> gGuns;  // UI thread only
std::optional<UiScan> gScan;     // scan thread only
std::uint64_t gNextGunsMs = 0;

std::mutex gMutex;  // guards the rest
std::vector<std::uintptr_t> gRoots;
UiScan::Names gNames;
std::uint32_t gInHand = 0;

void noteTree(void* widget) {
  auto w = reinterpret_cast<std::uintptr_t>(widget);
  std::uintptr_t p = 0;
  int up = 0;
  while (up < 64 && readAt(w + widget::kParent, p) && p) w = p, ++up;
  if (up == 0 || up == 64) return;  // not in a tree yet
  std::lock_guard lock(gMutex);
  if (gRoots.size() < kMaxRoots && std::ranges::find(gRoots, w) == gRoots.end())
    gRoots.push_back(w);
}

template <int N>
std::uintptr_t onRender(void* widget, void* a, void* b, void* c) {
  noteTree(widget);
  return gRender[N].load()(widget, a, b, c);
}

void onMinimapTick(void* minimap) {
  const std::uint64_t now = GetTickCount64();
  if (now >= gNextGunsMs) {
    if (!gNextGunsMs) logLine("minimap running");
    gNextGunsMs = now + kGunsEveryMs;
    noteTree(minimap);
    gGuns->tick();
    std::lock_guard lock(gMutex);
    gNames = gGuns->known();
    gInHand = gGuns->inHand();
  }
  gTick.load()(minimap);
}

bool isCode(std::uintptr_t at) {
  MEMORY_BASIC_INFORMATION m{};
  constexpr DWORD kRun = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                         PAGE_EXECUTE_WRITECOPY;
  return at && VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof m) &&
         m.State == MEM_COMMIT && (m.Protect & kRun);
}

// Puts `mine` in the entry and remembers what was there, whoever that belongs to.
template <class F>
bool chain(const rva::Entry& e, std::atomic<F>& before, F mine) {
  const std::uintptr_t at = gBase + e.at;
  std::uintptr_t now = 0;
  DWORD old = 0;
  char b[120];
  if (!readAt(at, now) || !isCode(now) ||
      !VirtualProtect(reinterpret_cast<void*>(at), sizeof now, PAGE_READWRITE, &old)) {
    std::snprintf(b, sizeof b, "class table entry %08X not usable", e.at);
    logLine(b);
    return false;
  }
  before = reinterpret_cast<F>(now);
  const bool ok = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at),
                                               reinterpret_cast<LONG64>(mine),
                                               static_cast<LONG64>(now)) == static_cast<LONG64>(now);
  VirtualProtect(reinterpret_cast<void*>(at), sizeof now, old, &old);
  std::snprintf(b, sizeof b, "class table entry %08X %s%s", e.at, ok ? "taken" : "changed meanwhile",
                now == gBase + e.original ? "" : ", after another mod's");
  logLine(b);
  return ok;
}

template <class F>
F gameFn(const rva::Fn& f) {
  return reinterpret_cast<F>(gBase + f.rva);
}

}  // namespace

bool probeStart(const ImageInfo& image) {
  gBase = image.base;
  bool usable = true, words = true;
  for (const rva::Fn& f : rva::kAll) {
    rva::Bytes16 live{};
    const EntryState state =
        readAt(gBase + f.rva, live) ? checkEntry(live, f.bytes) : EntryState::unknown;
    if (state == EntryState::original) continue;
    char b[160];
    std::snprintf(b, sizeof b, "code at rva 0x%08X %s: %s", f.rva,
                  state == EntryState::hooked ? "hooked by another mod, used as it is" : "unexpected",
                  bytesText(live).c_str());
    logLine(b);
    if (state == EntryState::hooked) continue;
    if (f.rva == rva::kWords.rva) words = false;
    else usable = false;
  }
  if (!usable) {
    logLine("probe idle");
    return false;
  }
  if (!words) logLine("the game's words cannot be looked up: guns and parts go by number only");
  const GunFns guns{
      gameFn<std::uintptr_t (*)()>(rva::kPlayerInventory),
      gameFn<std::uintptr_t (*)(std::uintptr_t, const std::uint64_t*)>(rva::kChildrenOf),
      gameFn<std::uintptr_t (*)(std::uint32_t)>(rva::kPedWeapons),
      gameFn<std::uintptr_t (*)(std::uintptr_t, std::uint32_t)>(rva::kSelected),
      gameFn<std::uintptr_t (*)(std::uint32_t, std::uint64_t)>(rva::kHeldObject),
      gameFn<std::uintptr_t (*)(std::uint32_t)>(rva::kWeaponOfObject),
      words ? gameFn<const char* (*)(const std::uint32_t*, std::uint32_t, std::uint8_t)>(rva::kWords)
            : nullptr,
      gBase + rva::kPlayerPed,
      gBase + rva::kObjectPool};
  gGuns.emplace(guns, [](const std::string& s) { logLine(s); });
  gScan.emplace(gBase, static_cast<std::uint32_t>(image.size),
                [](const std::string& s) { logLine(s); },
                [](int number, const std::string& text) {
                  char name[40];
                  std::snprintf(name, sizeof name, "snapshot-%02d.txt", number);
                  std::ofstream(logFolder() / name, std::ios::binary) << text;
                });
  if (!chain<TickFn>(rva::kMinimapTick, gTick, &onMinimapTick)) return false;
  chain<RenderFn>(rva::kPanelRender, gRender[0], &onRender<0>);
  chain<RenderFn>(rva::kControlRender, gRender[1], &onRender<1>);
  chain<RenderFn>(rva::kImageRender, gRender[2], &onRender<2>);
  logLine("watching");
  return true;
}

void probeScan(bool snapshotAsked) {
  std::vector<std::uintptr_t> roots;
  UiScan::Names names;
  std::uint32_t inHand = 0;
  {
    std::lock_guard lock(gMutex);
    // A tree that is gone: its memory is free or something else now.
    std::erase_if(gRoots, [](std::uintptr_t r) {
      std::uintptr_t table = 0, parent = 0;
      return !readAt(r, table) || table < gBase || table - gBase > 0x0B073000 ||
             !readAt(r + widget::kParent, parent) || parent;
    });
    roots = gRoots;
    names = gNames;
    inHand = gInHand;
  }
  if (!names.empty()) gScan->tick(roots, names, inHand, snapshotAsked, GetTickCount64());
  else if (snapshotAsked) logLine("F9: no guns read yet, no snapshot");
}
