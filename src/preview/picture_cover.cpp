#include "preview/picture_cover.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/widgets.h"

namespace {

constexpr std::uint32_t kShapeName = 0x57505601;  // not used by the game in these panels
constexpr std::uint64_t kCheckMs = 3000, kCheckWheelMs = 300;  // the wheel is not up for long
constexpr std::uint64_t kPaintMs = 250;  // a drawing is normally painted in the next frame
constexpr int kMaxAttachFailures = 3;  // each may leave a hidden widget behind

void* ptr(std::uintptr_t a) { return reinterpret_cast<void*>(a); }

// Everything that says where in its panel a widget goes.
struct Place {
  std::array<float, 4> margins{};
  std::array<float, 2> least{}, fixed{}, most{};
  std::array<std::uint32_t, 2> modes{}, align{};
  bool operator==(const Place&) const = default;
};
static_assert(sizeof(Place) == widget::kHAlign + 8 - widget::kMargins);
static_assert(offsetof(Place, fixed) == widget::kFixedSize - widget::kMargins);
static_assert(offsetof(Place, modes) == widget::kSizeModes - widget::kMargins);

}  // namespace

bool PictureCover::isPicture(std::uintptr_t w) const {
  return w && widgets::classOf(w, base_) == rva::kImageVtable && widgets::isNamed(w, names_);
}

bool PictureCover::stillThere() {
  if (!picture_) return false;
  if (isPicture(picture_)) return true;
  drop();
  return false;
}

void PictureCover::drop() {
  hide();
  forget();
}

void PictureCover::forget() {
  if (shape_) fns_.forgetShape(shape_);
  if (pictureHidden_) fns_.setPictureHidden(picture_, false);
  pictureHidden_ = visible_ = false;
  picture_ = panel_ = shape_ = 0;
  drawn_ = {};
  drawnGun_ = nullptr;
}

// On the wheel the shape gets the picture's own place in the panel, and its size as it is now.
// False if it cannot be read.
bool PictureCover::samePlace() {
  const auto size = widgets::sizeOf(picture_);
  Place want, now;
  if (!readAt(shape_ + widget::kMargins, now)) return false;
  if (kind_ == Kind::wheel && !readAt(picture_ + widget::kMargins, want)) return false;
  if (kind_ == Kind::hud) want = now;
  want.fixed = size;
  want.modes = {};
  if (now == want) return false;
  writeAt(shape_ + widget::kMargins, want);
  fns_.invalidateLayout(ptr(shape_));
  return true;
}

bool PictureCover::present() const {
  return panel_ && shape_ && widgets::parentOf(picture_) == panel_ &&
         widgets::childNamed(panel_, kShapeName) == shape_;
}

void PictureCover::hidePicture() {
  if (pictureHidden_) return;
  pictureHidden_ = true;
  fns_.setPictureHidden(picture_, true);
  fns_.markDirty(ptr(picture_), widget::kDirtyColour);
}

void PictureCover::showPicture() {
  if (!pictureHidden_) return;
  pictureHidden_ = false;
  fns_.setPictureHidden(picture_, false);
  if (isPicture(picture_)) fns_.markDirty(ptr(picture_), widget::kDirtyColour);
}

void PictureCover::hide() {
  showPicture();
  if (visible_ && present()) fns_.setVisible(ptr(shape_), 0);
  visible_ = false;
}

void PictureCover::show(const GunArt& gun, const FittedArt& fitted, std::uint64_t nowMs) {
  const bool wheel = kind_ == Kind::wheel;
  const float width = wheel ? gun.wheel.width : gun.width,
              height = wheel ? gun.wheel.height : gun.height;
  const auto size = widgets::sizeOf(picture_);
  // The picture fills its widget only while that has the picture's own proportions.
  if (size[0] <= 0 || size[1] <= 0 ||
      std::abs(size[0] / size[1] / (width / height) - 1) > 0.02f)
    return hide();
  if (!present()) {
    showPicture();
    visible_ = false;
    if (attachFailures_ >= kMaxAttachFailures) return;
    const auto attached = attach(widgets::parentOf(picture_));
    if (attached != Attachment::ready) {
      if (attached == Attachment::failed && ++attachFailures_ == kMaxAttachFailures)
        say("no place for the drawing beside the picture");
      return;
    }
  }

  const int opacity = widgets::opacityOf(picture_);
  if (opacity != opacity_) {
    writeAt(shape_ + widget::kOpacity, static_cast<std::int8_t>(opacity));
    fns_.markDirty(ptr(shape_), widget::kDirtyColour);
    opacity_ = opacity;
  }
  std::uint8_t onScreen = 0;
  readAt(shape_ + widget::kShown, onScreen);
  const bool resized = samePlace();
  const float scale = size[0] / width;
  if (drawn_ != fitted || drawnGun_ != &gun || drawnScale_ != scale) {
    fns_.setDrawing(shape_, wheel ? drawOnWheel(gun, fitted, scale) : drawFitted(fitted, scale));
    drawn_ = {};
    paintsBefore_ = fns_.paintCount(shape_);
    painted_ = false;
    drawnMs_ = nowMs;
  }
  // A repaint asked for while hidden never happened: ask again when it reappears.
  if (drawn_.parts.empty() || resized || !visible_ || (onScreen == 1 && onScreen_ != 1))
    fns_.markDirty(ptr(shape_), widget::kDirtyShape);
  drawn_ = fitted;
  drawnGun_ = &gun;
  drawnScale_ = scale;
  onScreen_ = onScreen;
  if (!visible_) {
    fns_.setVisible(ptr(shape_), 1);
    visible_ = true;
    shownMs_ = nowMs;
  }
  // The first picture goes once the drawing has been painted, and stays if it never is. Later ones
  // go at once, or the plain gun would flash up with every other gun.
  painted_ = painted_ || fns_.paintCount(shape_) != paintsBefore_;
  works_ = works_ || painted_;
  if (fitted.whole && (painted_ || (works_ && nowMs - drawnMs_ < kPaintMs))) hidePicture();
  else showPicture();
  check(nowMs);
}

PictureCover::Attachment PictureCover::attach(std::uintptr_t panel) {
  if (widgets::classOf(panel, base_) != rva::kPanelVtable) return Attachment::failed;
  std::uintptr_t shape = widgets::childNamed(panel, kShapeName);
  const bool found = shape != 0;
  std::uint32_t count = 0;
  readAt(panel + widget::kChildCount, count);
  if (!found) {
    if (fns_.queueShape) {
      auto fns = fns_;
      fns.queueShape = nullptr;
      const bool accepted = fns_.queueShape(panel, picture_,
          [fns, base = base_, picture = picture_, panel] {
            if (widgets::classOf(picture, base) != rva::kImageVtable ||
                widgets::parentOf(picture) != panel)
              return true;
            PictureCover cover(fns, base, {}, Kind::hud, {});
            cover.take(picture);
            return cover.attach(panel) == Attachment::ready;
          });
      return accepted ? Attachment::queued : Attachment::failed;
    }
    std::uint32_t capacity = 0;
    std::uintptr_t children = 0;
    if (!readAt(panel + widget::kChildCapacity, capacity) ||
        !readAt(panel + widget::kChildren, children) || count > 4096 || capacity < count)
      return Attachment::failed;
    std::uintptr_t heap = 0;
    fns_.heapEnter(&heap, 0);
    bool ok = capacity > count;
    if (!ok) {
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
      // Right after the picture, under whatever else lies over it.
      const auto all = widgets::childrenOf(panel);
      const auto at = std::ranges::find(all, picture_) - all.begin() + 1;
      const bool last = all.size() != count || at >= static_cast<std::ptrdiff_t>(count);
      ok = writeAt(shape + widget::kNameHash, kShapeName) &&
           writeAt(shape + widget::kSizeModes, std::array<std::uint32_t, 2>{0, 0}) &&
           writeAt(shape + widget::kMargins, std::array<float, 4>{}) &&
           writeAt(shape + widget::kHAlign, std::array<std::uint32_t, 2>{0, 0}) &&
           fns_.insertChild(ptr(panel), ptr(shape), last ? 0xFFFFFFFF : static_cast<std::uint32_t>(at)) != 0;
    }
    fns_.heapLeave(heap);
    if (!ok) return Attachment::failed;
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
  return Attachment::ready;
}

// Says once in the log whether the parts really got drawn.
void PictureCover::check(std::uint64_t nowMs) {
  if (checked_ || !visible_ || nowMs - shownMs_ < (kind_ == Kind::wheel ? kCheckWheelMs : kCheckMs)) return;
  checked_ = true;
  if (kind_ == Kind::wheel) {
    // Where both are, should they turn out not to lie on top of each other.
    Place p;
    readAt(picture_ + widget::kMargins, p);
    char b[160];
    std::snprintf(b, sizeof b, "place on the wheel: margins %g %g %g %g, modes %u %u, aligned %u %u",
                  p.margins[0], p.margins[1], p.margins[2], p.margins[3], p.modes[0], p.modes[1],
                  p.align[0], p.align[1]);
    say(b);
  }
  say(std::string(painted_ ? "parts on screen: " : "parts NOT painted: ") +
      widgets::describe(shape_, base_) + " beside " + widgets::describe(picture_, base_));
}

