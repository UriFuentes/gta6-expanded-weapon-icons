#include "preview/hud_icon.h"

#include <algorithm>
#include <cstdio>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/widgets.h"

namespace {

constexpr std::size_t kNodesPerTick = 150, kMaxNodes = 20000;
constexpr std::uint64_t kSearchEveryMs = 2000;
constexpr std::uint64_t kLookEveryMs = 100;
constexpr int kMaxPartLines = 200;
constexpr std::size_t kMaxUnknown = 20;

}  // namespace

// Goes through the HUD a few widgets at a time.
void HudIcon::search(std::uintptr_t inside, std::uint64_t nowMs) {
  if (todo_.empty()) {
    if (nowMs < searchAgainMs_) return;
    std::uintptr_t root = inside, p = 0;
    for (int i = 0; i < 64 && (p = widgets::parentOf(root)) != 0; ++i) root = p;
    todo_ = {root};
    next_ = 0;
  }
  for (std::size_t n = 0; n < kNodesPerTick && next_ < todo_.size(); ++n) {
    const std::uintptr_t w = todo_[next_++];
    if (cover_.isPicture(w)) {
      cover_.take(w);
      say("picture of the gun in hand found: " + widgets::chain(w, base_, 5));
      break;
    }
    if (todo_.size() < kMaxNodes)
      for (std::uintptr_t c : widgets::childrenOf(w)) todo_.push_back(c);
  }
  if (cover_.picture() || next_ >= todo_.size()) {
    todo_.clear();
    searchAgainMs_ = nowMs + kSearchEveryMs;
  }
}

void HudIcon::lookAtGun(const GunArt& gun, std::uint64_t nowMs) {
  if (gun_ != &gun) fitted_ = {}, lookAgainMs_ = 0;
  gun_ = &gun;
  if (nowMs < lookAgainMs_) return;
  lookAgainMs_ = nowMs + kLookEveryMs;
  const auto held = held_();
  // Put away, or not all there yet: it still has what it had.
  if (!held || held->name != gun.weapon || !held->hasObject || held->parts.empty()) return;
  std::vector<std::uint32_t> numbers;
  std::string s = std::string(gun.name) + " in hand, parts";
  for (const HeldGun::Part& p : held->parts) {
    char b[12];
    std::snprintf(b, sizeof b, " %08X", p.name);
    s += b;
    numbers.push_back(p.name);
  }
  fitted_ = fittedArt(gun, numbers);
  if (fitted_.unique) s += std::string(", it is ") + fitted_.unique->art.name;
  s += fitted_.painted         ? ": its own paint, parts"
       : fitted_.parts.empty() ? ": nothing to draw"
       : fitted_.whole         ? ": whole gun with"
                               : ": drawing";
  for (const Fit& f : gun.fits)
    if (!fitted_.parts.empty() && std::ranges::find(numbers, f.part) != numbers.end())
      s += std::string(" ") + f.name;
  for (const Paint& p : allPaints())
    if (std::ranges::find(numbers, p.number) != numbers.end())
      s += (p.area == Paint::kWrap ? ", wrap " : ", paint ") + std::string(p.name) +
           (p.area == Paint::kWrap ? "" : " on area " + std::to_string(p.area & ~Paint::kFinish));
  if (s != saidParts_ && partLines_ < kMaxPartLines) ++partLines_, say(s);
  saidParts_ = std::move(s);
}

void HudIcon::tick(std::uintptr_t inside, std::uint64_t nowMs) {
  if (cover_.picture() && !cover_.stillThere()) say("the picture is gone");
  if (!cover_.picture()) search(inside, nowMs);
  const std::uintptr_t picture = cover_.picture();
  if (!picture) return;
  std::uint64_t name = 0;
  const bool shown = widgets::isShown(picture) && readAt(picture + widget::kPicture, name);
  const GunArt* gun = shown ? gunWithPicture(name) : nullptr;
  if (gun) lookAtGun(*gun, nowMs);
  else if (shown) sayUnknown(name);
  if (!gun || fitted_.parts.empty()) return cover_.hide();
  cover_.show(*gun, fitted_, nowMs);
}

void HudIcon::sayUnknown(std::uint64_t picture) {
  if (!picture || unknown_.size() >= kMaxUnknown || std::ranges::find(unknown_, picture) != unknown_.end())
    return;
  unknown_.push_back(picture);
  const auto held = held_();
  char b[80];
  std::snprintf(b, sizeof b, "no art for picture %016llX, %08X in hand",
                static_cast<unsigned long long>(picture), held ? held->name : 0u);
  say(b);
}
