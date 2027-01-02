#include "preview/wheel_icons.h"

#include <algorithm>
#include <cstdio>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/widgets.h"

namespace {

constexpr std::uint64_t kFindEveryMs = 100, kLookEveryMs = 150, kHandEveryMs = 500;
constexpr std::uint64_t kWrongMs = 1000;  // parts being changed are not the same everywhere at once
constexpr std::size_t kMaxSlots = 16;
constexpr int kMaxLines = 300;

std::uint32_t nameOf(std::uintptr_t w) {
  std::uint32_t n = 0;
  return readAt(w + widget::kNameHash, n) ? n : 0;
}

std::string hex(std::uint32_t v) {
  char b[12];
  std::snprintf(b, sizeof b, "%08X", v);
  return b;
}

// Which parts, if they are few: a lone number is that of a set.
std::string listed(std::span<const std::uint32_t> parts) {
  std::string s;
  for (std::uint32_t n : parts.first(std::min<std::size_t>(parts.size(), 16))) s += " " + hex(n);
  return s;
}

std::string wordsFor(const FittedArt& a) {
  std::string s = a.unique ? std::string(a.unique->art.name) + ", " : "";
  return s + (a.painted         ? "its own paint"
              : a.parts.empty() ? "nothing to draw"
              : a.wrap.wrap ? "whole gun, wrap " + std::string(a.wrap.wrap->name)
              : a.paint != GunPaint{} ? "whole gun, painted"
              : a.whole         ? "whole gun"
                                : std::to_string(a.parts.size()) + " on top");
}

}  // namespace

WheelIcons::WheelIcons(const HudFns& fns, Guns guns, std::uintptr_t base, LogFn log)
    : fns_(fns), guns_(std::move(guns)), base_(base), log_(std::move(log)) {
  slots_.reserve(kMaxSlots);
}

void WheelIcons::say(const std::string& line) {
  if (log_ && lines_ < kMaxLines) ++lines_, log_("wheel: " + line);
}

bool WheelIcons::isWheel(std::uintptr_t w) const {
  return w && widgets::classOf(w, base_) == rva::kWheelVtable && nameOf(w) == wheel::kWheel;
}

std::uintptr_t WheelIcons::rootOf(std::uintptr_t w) const {
  if (!isWheel(w)) return 0;
  for (int i = 0; i < 64; ++i) {
    const std::uintptr_t p = widgets::parentOf(w);
    if (!p) return w;
    const auto children = widgets::childrenOf(p);
    if (std::ranges::find(children, w) == children.end()) return 0;
    w = p;
  }
  return 0;
}

void WheelIcons::leave(bool alive) {
  for (Slot& s : slots_)
    if (alive) s.cover.drop();
    else s.cover.forget();
  slots_.clear();
  up_ = false;
}

void WheelIcons::seen(std::uintptr_t picture) {
  if (nameOf(picture) != wheel::kGunPicture) return;
  const std::uintptr_t panel = widgets::parentOf(picture);
  if (!panel || nameOf(panel) != wheel::kPanel) return;
  const std::uintptr_t sector = widgets::parentOf(panel);
  const std::uintptr_t w = sector ? widgets::parentOf(sector) : 0;
  if (isWheel(w)) wheelIs(w);
}

void WheelIcons::findPictures() {
  for (std::uintptr_t panel : widgets::childrenOf(wheel_)) {
    const std::uint32_t name = nameOf(panel);
    if (!name) continue;
    auto s = std::ranges::find(slots_, panel, &Slot::panel);
    if (s == slots_.end()) {
      const std::uintptr_t inner = widgets::childNamed(panel, wheel::kPanel);
      if (!inner || slots_.size() >= kMaxSlots) continue;
      slots_.push_back({panel,
                        PictureCover(fns_, base_, [this](const std::string& l) { say(l); },
                                     PictureCover::Kind::wheel,
                                     {wheel::kGunPicture, wheel::kPanel, name, wheel::kWheel}),
                        nullptr,
                        {}});
      s = slots_.end() - 1;
    }
    if (s->cover.picture()) continue;
    const std::uintptr_t inner = widgets::childNamed(panel, wheel::kPanel);
    const std::uintptr_t picture = inner ? widgets::childNamed(inner, wheel::kGunPicture) : 0;
    if (s->cover.isPicture(picture)) s->cover.take(picture);
  }
}

std::vector<std::uint32_t> WheelIcons::partsOf(const CarriedGun& gun) const {
  const auto s = seenInHand_.find(gun.id);
  return s != seenInHand_.end() && s->second.marked == gun.parts ? s->second.onGun : markedOn(gun);
}

void WheelIcons::noteHand(const std::optional<HeldGun>& held, std::uint64_t nowMs) {
  if (held == lastHand_) return;
  lastHand_ = held;
  changedMs_ = nowMs;
}

std::vector<std::uint32_t> WheelIcons::markedOn(const CarriedGun& gun) const {
  if (gun.parts.size() == 1)
    if (const auto l = learned_.find(gun.parts[0]); l != learned_.end()) return l->second;
  return withoutKits(gun.parts);
}

FittedArt WheelIcons::artFor(const GunArt& gun, std::span<const CarriedGun> carried) {
  std::string line;
  const CarriedGun* best = nullptr;
  FittedArt art;
  bool clear = true;
  for (const CarriedGun& c : carried) {
    if (c.name != gun.item) continue;
    const bool inHand = heldGun_ == &gun && c.id == heldId_;
    const FittedArt a = inHand ? heldArt_ : fittedArt(gun, partsOf(c));
    line += (line.empty() ? " " : "; ") + std::string(inHand ? "in hand" : c.atHand ? "on the body" : "") +
            (c.equipped ? " equipped" : "") + (c.marked ? " marked" : "") + " in " + hex(c.slot) + " " +
            std::to_string(c.parts.size()) + " fitted" + listed(c.parts) + ", " + wordsFor(a);
    if (!best || c.rank() > best->rank()) best = &c, art = a, clear = true;
    else if (c.rank() == best->rank() && a != art) clear = false;
  }
  if (!best) line = " not in the inventory";
  if (!clear) line += " -> not clear which one it is", art = {};
  std::string& before = said_[gun.name];
  if (before != line) say(gun.name + (":" + line));
  before = std::move(line);
  return art;
}

// The gun in hand, from the gun itself; and whether the marks say the same about it.
void WheelIcons::compareWithHand(const std::optional<HeldGun>& held,
                                 std::span<const CarriedGun> carried, std::uint64_t nowMs) {
  heldGun_ = nullptr;
  heldId_ = {};
  if (!held || !held->hasObject || held->parts.empty()) return;
  const auto guns = allGunArt();
  // The id the hand is believed to have was not that of any gun in the one test there was, so the
  // only gun of this kind on the player's body will do as well.
  // Two kinds in the inventory can be one weapon in the hand: the ES9 and the ES18 are.
  const auto ofKind = [&](const CarriedGun& c) {
    return std::ranges::any_of(guns, [&](const GunArt& g) { return g.weapon == held->name && g.item == c.name; });
  };
  const auto onBody = [&](const CarriedGun& c) { return ofKind(c) && c.atHand; };
  const auto id = guns_.heldId();
  auto mine = std::ranges::find_if(carried, [&](const CarriedGun& c) { return ofKind(c) && id[0] && c.id == id; });
  if (mine == carried.end() && std::ranges::count_if(carried, onBody) == 1)
    mine = std::ranges::find_if(carried, onBody);
  if (mine == carried.end()) return;
  const auto gun = std::ranges::find(guns, mine->name, &GunArt::item);
  heldId_ = mine->id;
  std::vector<std::uint32_t> numbers;
  for (const HeldGun::Part& p : held->parts) numbers.push_back(p.name);
  heldGun_ = &*gun;
  heldArt_ = fittedArt(*gun, numbers);
  // One thing fitted that is no set the art file has, as on some of the shop's variants: the gun in
  // hand shows what it stands for.
  if (mine->parts.size() == 1 && numbers.size() > 1 && withoutKits(mine->parts) == mine->parts) {
    auto& known = learned_[mine->parts[0]];
    if (known != numbers) say(std::string("set ") + hex(mine->parts[0]) + " on the " + gun->name + " is" + listed(numbers));
    known = numbers;
  }
  if (lastMine_ && lastMine_->id == mine->id && lastMine_->parts != mine->parts) changedMs_ = nowMs;
  lastMine_ = *mine;
  if (heldArt_ == fittedArt(*gun, markedOn(*mine))) {
    if (seenInHand_.erase(mine->id)) say("the inventory agrees with the gun in hand again");
    return;
  }
  if (!mine->id[0] || nowMs - changedMs_ < kWrongMs) return;
  Seen& seen = seenInHand_[mine->id];
  if (seen.marked == mine->parts && seen.onGun == numbers) return;
  seen = {mine->parts, numbers};
  std::string s = std::string("the inventory has other parts on the ") + gun->name +
                  " than the gun in hand, which is believed. On it:";
  for (std::uint32_t n : numbers) s += " " + hex(n);
  s += " | marked:";
  for (std::uint32_t n : mine->parts) s += " " + hex(n);
  say(s);
}

void WheelIcons::lookAtGuns(std::uint64_t nowMs) {
  // The gun in hand is asked for too, even if it is not on the wheel, for the comparison.
  std::vector<std::uint32_t> names;
  for (const Slot& s : slots_)
    if (s.gun && std::ranges::find(names, s.gun->item) == names.end()) names.push_back(s.gun->item);
  if (names.empty()) return;
  const auto held = guns_.held();
  noteHand(held, nowMs);
  for (const GunArt& g : allGunArt())
    if (held && g.weapon == held->name && std::ranges::find(names, g.item) == names.end())
      names.push_back(g.item);
  const std::vector<CarriedGun> carried = guns_.carried(names);
  compareWithHand(held, carried, nowMs);
  for (Slot& s : slots_) {
    if (!s.gun) continue;
    s.fitted = wholeArt(*s.gun, artFor(*s.gun, carried));
  }
}

void WheelIcons::tick(std::uint64_t nowMs) {
  // The wheel is often up for less time than it takes to be sure about the gun in hand.
  if (!up_ && nowMs >= handAgainMs_) {
    handAgainMs_ = nowMs + kHandEveryMs;
    noteHand(guns_.held(), nowMs);
  }
  const std::uintptr_t found = seen_.load(std::memory_order_relaxed);
  if (found != wheel_) {
    // The old one may have been freed; it is only touched if it is still in the same tree.
    const std::uintptr_t root = rootOf(wheel_);
    leave(root && root == rootOf(found));
    wheel_ = found;
    say("found: " + widgets::chain(wheel_, base_, 3));
  }
  if (!wheel_) return;
  if (!rootOf(wheel_)) return leave(false);
  if (!widgets::isShown(wheel_)) {
    if (up_)
      for (Slot& s : slots_) s.cover.away();
    up_ = false;
    return;
  }
  if (!up_) findAgainMs_ = lookAgainMs_ = 0;
  up_ = true;
  if (nowMs >= findAgainMs_) {
    findAgainMs_ = nowMs + kFindEveryMs;
    findPictures();
  }
  bool changed = false;
  for (Slot& s : slots_) {
    std::uint64_t name = 0;
    const GunArt* gun = s.cover.stillThere() && widgets::isShown(s.cover.picture()) &&
                                readAt(s.cover.picture() + widget::kPicture, name)
                            ? gunWithWheelPicture(name)
                            : nullptr;
    if (gun != s.gun) s.fitted = {}, changed = true;
    s.gun = gun;
  }
  if (changed || nowMs >= lookAgainMs_) {
    lookAgainMs_ = nowMs + kLookEveryMs;
    lookAtGuns(nowMs);
  }
  for (Slot& s : slots_) {
    if (!s.cover.picture()) continue;
    if (s.gun && !s.fitted.parts.empty()) s.cover.show(*s.gun, s.fitted, nowMs);
    else s.cover.hide();
  }
}
