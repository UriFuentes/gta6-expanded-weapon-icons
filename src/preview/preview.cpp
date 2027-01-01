#include "preview/preview.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <optional>
#include <string>

#include "game/addresses.h"
#include "game/entry_check.h"
#include "game/safe_mem.h"
#include "plugin/log.h"
#include "preview/art_data.h"
#include "preview/hud_icon.h"
#include "preview/paint.h"

namespace {

using TickFn = void (*)(void*);

std::uintptr_t gBase = 0;
std::atomic<TickFn> gTick{nullptr};
std::optional<GunReader> gGuns;  // both UI thread only
std::optional<HudIcon> gIcon;
std::uint64_t gLastMs = 0;

void onMinimapTick(void* minimap) {
  const std::uint64_t now = GetTickCount64();
  if (now != gLastMs) {  // there can be more than one minimap
    if (!gLastMs) logLine("minimap running");
    gLastMs = now;
    gIcon->tick(reinterpret_cast<std::uintptr_t>(minimap), now);
  }
  gTick.load()(minimap);
}

template <class F>
F gameFn(const rva::Fn& f) {
  return reinterpret_cast<F>(gBase + f.rva);
}

bool usable(const rva::Fn& f) {
  rva::Bytes16 live{};
  const EntryState state =
      readAt(gBase + f.rva, live) ? checkEntry(live, f.bytes) : EntryState::unknown;
  if (state == EntryState::original) return true;
  char b[160];
  std::snprintf(b, sizeof b, "code at rva 0x%08X %s: %s", f.rva,
                state == EntryState::hooked ? "hooked by another mod, used as it is" : "unexpected",
                bytesText(live).c_str());
  logLine(b);
  return state == EntryState::hooked;
}

// Puts our function in the minimap's class table and calls what was there afterwards, whoever
// that belongs to: Stash Breakdown uses the same entry.
bool takeTick() {
  const std::uintptr_t at = gBase + rva::kMinimapTick.at;
  std::uintptr_t now = 0;
  DWORD old = 0;
  MEMORY_BASIC_INFORMATION m{};
  constexpr DWORD kRun = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                         PAGE_EXECUTE_WRITECOPY;
  if (!readAt(at, now) || !VirtualQuery(reinterpret_cast<const void*>(now), &m, sizeof m) ||
      m.State != MEM_COMMIT || !(m.Protect & kRun) ||
      !VirtualProtect(reinterpret_cast<void*>(at), sizeof now, PAGE_READWRITE, &old))
    return false;
  gTick = reinterpret_cast<TickFn>(now);
  const auto before = static_cast<LONG64>(now);
  const bool ok = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at),
                                               reinterpret_cast<LONG64>(&onMinimapTick),
                                               before) == before;
  VirtualProtect(reinterpret_cast<void*>(at), sizeof now, old, &old);
  if (ok && now != gBase + rva::kMinimapTick.original) logLine("runs before another mod's minimap function");
  return ok;
}

}  // namespace

bool previewStart(const ImageInfo& image) {
  gBase = image.base;
  if (!loadGunArt(artFile())) {
    logLine("art missing or damaged: mod idle");
    return false;
  }
  bool ok = true;
  for (const rva::Fn& f : rva::kDrawing) ok = usable(f) && ok;
  for (const rva::Fn& f : {rva::kPedWeapons, rva::kSelected, rva::kHeldObject, rva::kWeaponOfObject})
    ok = usable(f) && ok;
  if (!ok) {
    logLine("mod idle");
    return false;
  }
  const PaintFns paint{gameFn<void (*)(void*, void*)>(rva::kWidgetRender),
                       gameFn<std::uint8_t (*)(void*)>(rva::kNodeValid),
                       gameFn<void (*)(void*, std::uint64_t)>(rva::kReserveBytes),
                       gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowFills),
                       gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowStrokes),
                       gameFn<void (*)(void*, void*)>(rva::kSetNodePath),
                       gBase + rva::kShapeAllocator,
                       gBase + rva::kPathVtable};
  if (!paintInit(paint, gBase + rva::kShapeVtable, gBase + rva::kShapeRender.rva)) {
    logLine("shape class not as expected: mod idle");
    return false;
  }
  GunFns guns{};
  guns.pedWeapons = gameFn<std::uintptr_t (*)(std::uint32_t)>(rva::kPedWeapons);
  guns.selected = gameFn<std::uintptr_t (*)(std::uintptr_t, std::uint32_t)>(rva::kSelected);
  guns.heldObject = gameFn<std::uintptr_t (*)(std::uint32_t, std::uint64_t)>(rva::kHeldObject);
  guns.weaponOfObject = gameFn<std::uintptr_t (*)(std::uint32_t)>(rva::kWeaponOfObject);
  guns.playerPed = gBase + rva::kPlayerPed;
  guns.objectPool = gBase + rva::kObjectPool;
  const auto log = [](const std::string& s) { logLine(s); };
  gGuns.emplace(guns, log);
  const HudFns hud{gameFn<void* (*)()>(rva::kNewShape),
                   gameFn<std::uint8_t (*)(void*, void*, std::uint32_t)>(rva::kInsertChild),
                   gameFn<void (*)(void*, std::uint32_t)>(rva::kMarkDirty),
                   gameFn<void (*)(void*, std::uint8_t)>(rva::kSetVisible),
                   gameFn<void (*)(void*)>(rva::kInvalidateLayout),
                   gameFn<void* (*)(void*, std::uint32_t)>(rva::kHeapEnter),
                   gameFn<void (*)(std::uintptr_t)>(rva::kHeapLeave),
                   gameFn<void* (*)(std::uint64_t, std::uint64_t)>(rva::kHeapAlloc),
                   &paintAdoptShape,
                   &paintSet,
                   &paintCount};
  gIcon.emplace(hud, [] { return gGuns->readHeld(); }, gBase, log);
  if (!takeTick()) {
    logLine("minimap class not usable: mod idle");
    return false;
  }
  std::size_t parts = 0;
  for (const GunArt& g : allGunArt()) parts += g.fits.size();
  logLine("running, art for " + std::to_string(allGunArt().size()) + " guns and " +
          std::to_string(parts) + " parts, " +
          (allPaintedGuns().empty() ? "normal icons for unique guns"
                                    : std::to_string(allPaintedGuns().size()) + " unique guns"));
  return true;
}
