#include "preview/preview.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <cstdio>
#include <optional>
#include <string>

#include "game/addresses.h"
#include "game/entry_check.h"
#include "game/safe_mem.h"
#include "plugin/log.h"
#include "preview/art_data.h"
#include "preview/hidden_pictures.h"
#include "preview/hud_icon.h"
#include "preview/paint.h"
#include "preview/wheel_icons.h"
#ifndef _WIN32
#include "native/host.h"
#endif

namespace {

using TickFn = void (GAMEAPI *)(void*);

#ifdef _WIN32
template <class F>
void during(F&& work) { work(); }
#else
using host::during, host::GetTickCount64;
#endif

std::uintptr_t gBase = 0;
std::atomic<TickFn> gTick{nullptr}, gWheelTick{nullptr};
std::atomic<RenderFn> gImageRender{nullptr};
std::optional<GunReader> gGuns;  // both UI thread only
std::optional<HudIcon> gIcon;
std::optional<WheelIcons> gWheel;  // not there if the inventory cannot be read
std::uint64_t gLastMs = 0, gLastWheelMs = 0;

// From whatever the game calls often while the wheel is up, once in a frame.
void wheelTick(std::uint64_t now) {
  if (!gWheel || now == gLastWheelMs) return;
  gLastWheelMs = now;
  gWheel->tick(now);
}

void GAMEAPI onMinimapTick(void* minimap) {
  during([&] {
    const std::uint64_t now = GetTickCount64();
    if (now == gLastMs) return;  // there can be more than one minimap
    if (!gLastMs) logLine("minimap running");
    gLastMs = now;
    gIcon->tick(reinterpret_cast<std::uintptr_t>(minimap), now);
    wheelTick(now);
  });
  gTick.load()(minimap);
}

void GAMEAPI onWheelTick(void* wheel) {
  during([&] {
    gWheel->wheelIs(reinterpret_cast<std::uintptr_t>(wheel));
    wheelTick(GetTickCount64());
  });
  gWheelTick.load()(wheel);
}

// Every picture of the game that is redrawn comes through here.
std::uintptr_t GAMEAPI onImageRender(void* image, void* a, void* b, void* c) {
  during([&] {
    if (gWheel) gWheel->seen(reinterpret_cast<std::uintptr_t>(image));
  });
  return renderPicture(gImageRender.load(), image, a, b, c);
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
                stateText(state), bytesText(live).c_str());
  logLine(b);
  return state != EntryState::unknown;
}

// Puts our function in an entry of a class table. What was there is called afterwards, whoever that
// belongs to: Stash Breakdown uses the minimap's too.
template <class F>
bool takeEntry(const rva::Entry& e, std::atomic<F>& before, F mine, const char* what) {
  const std::uintptr_t at = gBase + e.at;
  std::uintptr_t now = 0;
#ifndef _WIN32
  if (!readAt(at, now) || !host::isReadable(now, 16)) return false;
  before = reinterpret_cast<F>(now);
  const bool ok = host::replacePointer(at, now, reinterpret_cast<std::uintptr_t>(mine));
#else
  DWORD old = 0;
  MEMORY_BASIC_INFORMATION m{};
  constexpr DWORD kRun = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                         PAGE_EXECUTE_WRITECOPY;
  if (!readAt(at, now) || !VirtualQuery(reinterpret_cast<const void*>(now), &m, sizeof m) ||
      m.State != MEM_COMMIT || !(m.Protect & kRun) ||
      !VirtualProtect(reinterpret_cast<void*>(at), sizeof now, PAGE_READWRITE, &old))
    return false;
  before = reinterpret_cast<F>(now);
  const auto expected = static_cast<LONG64>(now);
  const bool ok = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at),
                                               reinterpret_cast<LONG64>(mine), expected) == expected;
  VirtualProtect(reinterpret_cast<void*>(at), sizeof now, old, &old);
#endif
  if (ok && now != gBase + e.original)
    logLine(std::string("runs before another mod's function for the ") + what);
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
  // Without these only the wheel stays as the game has it.
  bool inventory = true;
  for (const rva::Fn& f : {rva::kPlayerInventory, rva::kChildrenOf}) inventory = usable(f) && inventory;
  const PaintFns paint{gameFn<void (GAMEAPI *)(void*, void*)>(rva::kWidgetRender),
                       gameFn<std::uint8_t (GAMEAPI *)(void*)>(rva::kNodeValid),
                       gameFn<void (GAMEAPI *)(void*, std::uint64_t)>(rva::kReserveBytes),
                       gameFn<void (GAMEAPI *)(void*, void*, std::uint64_t)>(rva::kGrowFills),
                       gameFn<void (GAMEAPI *)(void*, void*, std::uint64_t)>(rva::kGrowStrokes),
                       gameFn<void (GAMEAPI *)(void*, void*)>(rva::kSetNodePath),
                       gBase + rva::kShapeAllocator,
                       gBase + rva::kPathVtable};
  if (!paintInit(paint, gBase + rva::kShapeVtable, gBase + rva::kShapeRender.rva)) {
    logLine("shape class not as expected: mod idle");
    return false;
  }
  GunFns guns{};
  if (inventory) {
    guns.playerInventory = gameFn<std::uintptr_t (GAMEAPI *)()>(rva::kPlayerInventory);
    guns.childrenOf = gameFn<std::uintptr_t (GAMEAPI *)(std::uintptr_t, const std::uint64_t*)>(rva::kChildrenOf);
  }
  guns.pedWeapons = gameFn<std::uintptr_t (GAMEAPI *)(std::uint32_t)>(rva::kPedWeapons);
  guns.selected = gameFn<std::uintptr_t (GAMEAPI *)(std::uintptr_t, std::uint32_t)>(rva::kSelected);
  guns.heldObject = gameFn<std::uintptr_t (GAMEAPI *)(std::uint32_t, std::uint64_t)>(rva::kHeldObject);
  guns.weaponOfObject = gameFn<std::uintptr_t (GAMEAPI *)(std::uint32_t)>(rva::kWeaponOfObject);
  guns.playerPed = gBase + rva::kPlayerPed;
  guns.objectPool = gBase + rva::kObjectPool;
  const auto log = [](const std::string& s) { logLine(s); };
  gGuns.emplace(guns, log);
  const HudFns hud{gameFn<void* (GAMEAPI *)()>(rva::kNewShape),
                   gameFn<std::uint8_t (GAMEAPI *)(void*, void*, std::uint32_t)>(rva::kInsertChild),
                   gameFn<void (GAMEAPI *)(void*, std::uint32_t)>(rva::kMarkDirty),
                   gameFn<void (GAMEAPI *)(void*, std::uint8_t)>(rva::kSetVisible),
                   gameFn<void (GAMEAPI *)(void*)>(rva::kInvalidateLayout),
                   gameFn<void* (GAMEAPI *)(void*, std::uint32_t)>(rva::kHeapEnter),
                   gameFn<void (GAMEAPI *)(std::uintptr_t)>(rva::kHeapLeave),
                   gameFn<void* (GAMEAPI *)(std::uint64_t, std::uint64_t)>(rva::kHeapAlloc),
                   &paintAdoptShape,
                   &paintSet,
                   &paintCount,
                   &paintForget,
                   &setPictureHidden};
  gIcon.emplace(hud, [] { return gGuns->readHeld(); }, gBase, log);
  if (inventory) {
    gWheel.emplace(hud,
                   WheelIcons::Guns{[](std::span<const std::uint32_t> n) { return gGuns->readGuns(n); },
                                    [] { return gGuns->readHeld(); }, [] { return gGuns->heldId(); }},
                   gBase, log);
    takeEntry<TickFn>(rva::kWheelTick, gWheelTick, &onWheelTick, "wheel");  // the other two will do
  } else {
    logLine("the inventory cannot be read: the wheel's icons stay as they are");
  }
  if (!takeEntry<RenderFn>(rva::kImageRender, gImageRender, &onImageRender, "pictures")) {
    logLine("picture class not usable: mod idle");
    return false;
  }
  if (!takeEntry<TickFn>(rva::kMinimapTick, gTick, &onMinimapTick, "minimap")) {
    logLine("minimap class not usable: mod idle");
    return false;
  }
  std::size_t parts = 0;
  for (const GunArt& g : allGunArt()) parts += g.fits.size();
  logLine("running, art for " + std::to_string(allGunArt().size()) + " guns and " +
          std::to_string(parts) + " parts, " +
          (allPaintedGuns().empty() ? "normal icons for unique guns"
                                    : std::to_string(allPaintedGuns().size()) + " unique guns") +
          ", " + (allPaints().empty() ? "no colours or wraps" : std::to_string(allPaints().size()) + " colours and wraps"));
  return true;
}
