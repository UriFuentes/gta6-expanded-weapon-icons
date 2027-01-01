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
#include "preview/hidden_pictures.h"
#include "preview/hud_icon.h"
#include "preview/paint.h"
#include "preview/panel_edits.h"
#include "preview/wheel_icons.h"

namespace {

using TickFn = void (*)(void*);
using LayoutFn = void (*)(void*, void*);

std::uintptr_t gBase = 0;
std::atomic<TickFn> gTick{nullptr}, gWheelTick{nullptr};
std::atomic<RenderFn> gImageRender{nullptr};
std::atomic<LayoutFn> gPanelLayout{nullptr};
PanelEdits gPanelEdits;
void (*gInvalidateLayout)(void*) = nullptr;
std::optional<GunReader> gGuns;  // both UI thread only
std::optional<HudIcon> gIcon;
std::optional<WheelIcons> gWheel;  // not there if the inventory cannot be read
std::uint64_t gLastMs = 0, gLastWheelMs = 0;

bool queueShape(std::uintptr_t panel, std::uintptr_t picture, PanelEdits::Edit edit) {
  if (!gPanelEdits.request(panel, picture, std::move(edit))) return false;
  gInvalidateLayout(reinterpret_cast<void*>(panel));
  return true;
}

void onPanelLayout(void* panel, void* state) {
  gPanelEdits.apply(reinterpret_cast<std::uintptr_t>(panel));
  gPanelLayout.load()(panel, state);
}

// From whatever the game calls often while the wheel is up, once in a frame.
void wheelTick(std::uint64_t now) {
  if (!gWheel || now == gLastWheelMs) return;
  gLastWheelMs = now;
  gWheel->tick(now);
}

void onMinimapTick(void* minimap) {
  const std::uint64_t now = GetTickCount64();
  if (now != gLastMs) {  // there can be more than one minimap
    if (!gLastMs) logLine("minimap running");
    gLastMs = now;
    gIcon->tick(reinterpret_cast<std::uintptr_t>(minimap), now);
    wheelTick(now);
  }
  gTick.load()(minimap);
}

void onWheelTick(void* wheel) {
  gWheel->wheelIs(reinterpret_cast<std::uintptr_t>(wheel));
  wheelTick(GetTickCount64());
  gWheelTick.load()(wheel);
}

// Every picture of the game that is redrawn comes through here.
std::uintptr_t onImageRender(void* image, void* a, void* b, void* c) {
  if (gWheel) gWheel->seen(reinterpret_cast<std::uintptr_t>(image));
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
  std::uintptr_t layout = 0;
  if (!readAt(gBase + rva::kPanelLayout.at, layout) ||
      layout != gBase + rva::kPanelLayout.original) {
    logLine("panel layout callback not as expected: mod idle");
    return false;
  }
  // Without these only the wheel stays as the game has it.
  bool inventory = true;
  for (const rva::Fn& f : {rva::kPlayerInventory, rva::kChildrenOf}) inventory = usable(f) && inventory;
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
  if (inventory) {
    guns.playerInventory = gameFn<std::uintptr_t (*)()>(rva::kPlayerInventory);
    guns.childrenOf = gameFn<std::uintptr_t (*)(std::uintptr_t, const std::uint64_t*)>(rva::kChildrenOf);
  }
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
                   &paintCount,
                   &paintForget,
                    &setPictureHidden,
                    &queueShape};
  gInvalidateLayout = hud.invalidateLayout;
  if (!takeEntry<LayoutFn>(rva::kPanelLayout, gPanelLayout, &onPanelLayout, "panel layout")) {
    logLine("panel layout class not usable: mod idle");
    return false;
  }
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
                                    : std::to_string(allPaintedGuns().size()) + " unique guns"));
  return true;
}
