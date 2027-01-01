#include "preview/hud_icon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/widgets.h"

namespace {

constexpr std::uint32_t kShapeName = 0x57505601;  // not used by the game in that panel
constexpr std::size_t kNodesPerTick = 150, kMaxNodes = 20000;
constexpr std::uint64_t kSearchEveryMs = 2000;
constexpr std::uint64_t kLookEveryMs = 100;
constexpr std::uint64_t kCheckMs = 3000;
constexpr int kMaxAttachFailures = 3;  // each may leave a hidden widget behind
constexpr int kMaxPartLines = 200;
constexpr std::size_t kMaxUnknown = 20;

void* ptr(std::uintptr_t a) { return reinterpret_cast<void*>(a); }

}  // namespace

bool HudIcon::isPicture(std::uintptr_t w) const {
  return w && widgets::classOf(w, base_) == rva::kImageVtable &&
         widgets::isNamed(w, hud::kGunPicture);
}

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
    if (isPicture(w)) {
      picture_ = w;
      say("picture of the gun in hand found: " + widgets::chain(w, base_, 5));
      break;
    }
    if (todo_.size() < kMaxNodes)
      for (std::uintptr_t c : widgets::childrenOf(w)) todo_.push_back(c);
  }
  if (picture_ || next_ >= todo_.size()) {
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
  if (s != saidParts_ && partLines_ < kMaxPartLines) ++partLines_, say(s);
  saidParts_ = std::move(s);
}

void HudIcon::tick(std::uintptr_t inside, std::uint64_t nowMs) {
  if (picture_ && !isPicture(picture_)) {
    say("the picture is gone");
    hide();
    pictureHidden_ = false;
    picture_ = 0;
  }
  if (!picture_) search(inside, nowMs);
  if (!picture_) return;
  std::uint64_t name = 0;
  const bool shown = widgets::isShown(picture_) && readAt(picture_ + widget::kPicture, name);
  const GunArt* gun = shown ? gunWithPicture(name) : nullptr;
  if (gun) lookAtGun(*gun, nowMs);
  else if (shown) sayUnknown(name);
  if (!gun || fitted_.parts.empty()) return hide();
  show(*gun, nowMs);
  check(nowMs);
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

bool HudIcon::present() const {
  return panel_ && shape_ && widgets::parentOf(picture_) == panel_ &&
         widgets::childNamed(panel_, kShapeName) == shape_;
}

// The game's picture goes on being what it is, only fully transparent.
void HudIcon::hidePicture() {
  std::int8_t now = -1;
  if (!readAt(picture_ + widget::kOpacity, now)) return;
  if (pictureHidden_ && now == 0) return;
  pictureOpacity_ = now;  // also when the game has just set another one
  if (!writeAt(picture_ + widget::kOpacity, std::int8_t{0})) return;
  pictureHidden_ = true;
  fns_.markDirty(ptr(picture_), widget::kDirtyColour);
}

void HudIcon::showPicture() {
  if (!pictureHidden_) return;
  pictureHidden_ = false;
  std::int8_t now = 0;
  if (!isPicture(picture_) || !readAt(picture_ + widget::kOpacity, now) || now != 0) return;
  writeAt(picture_ + widget::kOpacity, pictureOpacity_);
  fns_.markDirty(ptr(picture_), widget::kDirtyColour);
}

void HudIcon::hide() {
  showPicture();
  if (visible_ && present()) fns_.setVisible(ptr(shape_), 0);
  visible_ = false;
}

void HudIcon::show(const GunArt& gun, std::uint64_t nowMs) {
  const auto size = widgets::sizeOf(picture_);
  // The picture fills its widget only while that has the picture's own proportions.
  if (size[0] <= 0 || size[1] <= 0 ||
      std::abs(size[0] / size[1] / (gun.width / gun.height) - 1) > 0.02f)
    return hide();
  if (!present()) {
    showPicture();
    visible_ = false;
    if (attachFailures_ >= kMaxAttachFailures) return;
    if (!attach(widgets::parentOf(picture_))) {
      if (++attachFailures_ == kMaxAttachFailures) say("no place for the drawing beside the picture");
      return;
    }
  }

  const int opacity = pictureHidden_ && widgets::opacityOf(picture_) == 0
                          ? (pictureOpacity_ < 0 ? 100 : std::min<int>(pictureOpacity_, 100))
                          : widgets::opacityOf(picture_);
  if (opacity != opacity_) {
    writeAt(shape_ + widget::kOpacity, static_cast<std::int8_t>(opacity));
    fns_.markDirty(ptr(shape_), widget::kDirtyColour);
    opacity_ = opacity;
  }
  std::array<float, 2> now{};
  std::uint8_t onScreen = 0;
  readAt(shape_ + widget::kFixedSize, now);
  readAt(shape_ + widget::kShown, onScreen);
  const bool resized = now != size;
  if (resized) {
    writeAt(shape_ + widget::kFixedSize, size);
    fns_.invalidateLayout(ptr(shape_));
  }
  const float scale = size[0] / gun.width;
  if (drawn_ != fitted_ || drawnScale_ != scale) {
    fns_.setDrawing(drawFitted(fitted_, scale));
    drawn_ = {};
    paintsBefore_ = fns_.paintCount();
    painted_ = false;
  }
  // A repaint asked for while hidden never happened: ask again when it reappears.
  if (drawn_.parts.empty() || resized || !visible_ || (onScreen == 1 && onScreen_ != 1))
    fns_.markDirty(ptr(shape_), widget::kDirtyShape);
  drawn_ = fitted_;
  drawnScale_ = scale;
  onScreen_ = onScreen;
  if (!visible_) {
    fns_.setVisible(ptr(shape_), 1);
    visible_ = true;
    shownMs_ = nowMs;
  }
  // The picture goes once this very drawing has been painted, and stays if it never is.
  painted_ = painted_ || fns_.paintCount() != paintsBefore_;
  if (fitted_.whole && painted_) hidePicture();
  if (!fitted_.whole) showPicture();
}

bool HudIcon::attach(std::uintptr_t panel) {
  if (widgets::classOf(panel, base_) != rva::kPanelVtable) return false;
  std::uintptr_t shape = widgets::childNamed(panel, kShapeName);
  const bool found = shape != 0;
  std::uint32_t count = 0;
  readAt(panel + widget::kChildCount, count);
  if (!found) {
    std::uint32_t capacity = 0;
    std::uintptr_t children = 0;
    if (!readAt(panel + widget::kChildCapacity, capacity) ||
        !readAt(panel + widget::kChildren, children) || count > 4096 || capacity < count)
      return false;
    std::uintptr_t heap = 0;
    fns_.heapEnter(&heap, 0);
    bool ok = capacity > count;
    if (!ok) {
      // Make room first and leave the old list allocated, so that nothing going through the
      // list right now is left with freed memory.
      const std::uint32_t bigger = count + 4;
      void* list = fns_.heapAlloc(8, bigger * 8ull);
      if (list && (count == 0 || safeCopy(list, ptr(children), count * 8ull)))
        ok = writeAt(panel + widget::kChildren, reinterpret_cast<std::uintptr_t>(list)) &&
             writeAt(panel + widget::kChildCapacity, bigger);
    }
    if (ok) {
      shape = reinterpret_cast<std::uintptr_t>(fns_.newShape());
      ok = shape && fns_.adoptShape(shape);
    }
    if (ok) {
      fns_.setVisible(ptr(shape), 0);
      ok = writeAt(shape + widget::kNameHash, kShapeName) &&
           writeAt(shape + widget::kSizeModes, std::array<std::uint32_t, 2>{0, 0}) &&
           writeAt(shape + widget::kMargins, std::array<float, 4>{}) &&
           writeAt(shape + widget::kHAlign, std::array<std::uint32_t, 2>{0, 0}) &&
           fns_.insertChild(ptr(panel), ptr(shape), 0xFFFFFFFF) != 0;
    }
    fns_.heapLeave(heap);
    if (!ok) return false;
  }
  panel_ = panel;
  shape_ = shape;
  onScreen_ = 0;
  opacity_ = -1;
  drawn_ = {};
  checked_ = false;
  char b[60];
  std::snprintf(b, sizeof b, " (%u children)", count);
  say(std::string(found ? "drawing found again in " : "drawing added to ") +
      widgets::describe(panel, base_) + b);
  return true;
}

// Says once in the log whether the parts really got drawn.
void HudIcon::check(std::uint64_t nowMs) {
  if (checked_ || !visible_ || nowMs - shownMs_ < kCheckMs) return;
  checked_ = true;
  say(std::string(painted_ ? "parts on screen: " : "parts NOT painted: ") +
      widgets::describe(shape_, base_) + " beside " + widgets::describe(picture_, base_));
}
