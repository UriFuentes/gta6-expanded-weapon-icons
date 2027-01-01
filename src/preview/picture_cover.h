#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include "preview/gun_art.h"

// The game's own functions this needs. Plain pointers so tests can stand in for them.
struct HudFns {
  void* (*newShape)();
  std::uint8_t (*insertChild)(void* panel, void* child, std::uint32_t index);
  void (*markDirty)(void* widget, std::uint32_t flags);
  void (*setVisible)(void* widget, std::uint8_t visible);
  void (*invalidateLayout)(void* widget);
  void* (*heapEnter)(void* saved, std::uint32_t heap);  // writes the previous heap to `saved`
  void (*heapLeave)(std::uintptr_t saved);
  void* (*heapAlloc)(std::uint64_t align, std::uint64_t size);
  bool (*adoptShape)(std::uintptr_t widget);
  void (*setDrawing)(std::uintptr_t widget, Drawing drawing);
  std::uint32_t (*paintCount)(std::uintptr_t widget);
  void (*forgetShape)(std::uintptr_t widget);
  void (*setPictureHidden)(std::uintptr_t picture, bool hidden);
  bool (*queueShape)(std::uintptr_t panel, std::uintptr_t picture, std::function<bool()> edit) = nullptr;
};

using LogFn = std::function<void(const std::string&)>;

// Draws fitted parts over one of the game's pictures of a gun: one shape of our own in the panel
// that holds the picture. If a part takes the place of something in the picture, the shape is the
// whole gun and the picture is drawn transparent for as long as that shows. Apart from the panel's
// list of children the game's widgets are only read. UI thread only.
class PictureCover {
 public:
  // The HUD's panel is exactly as large as its picture; on the wheel the picture has its own place
  // in the panel, and other things lie over it.
  enum class Kind { hud, wheel };
  // What the picture and what it is in are named, innermost first.
  using Names = std::array<std::uint32_t, 4>;
  PictureCover(const HudFns& fns, std::uintptr_t base, LogFn log, Kind kind, const Names& names)
      : fns_(fns), base_(base), log_(std::move(log)), kind_(kind), names_(names) {}

  bool isPicture(std::uintptr_t w) const;
  std::uintptr_t picture() const { return picture_; }
  void take(std::uintptr_t picture) { picture_ = picture; }
  // After take(): whether the picture is still there. If not, everything about it is dropped.
  bool stillThere();
  // Gives the picture back and forgets it.
  void drop();
  // The same without touching the game's widgets, for when they have gone.
  void forget();

  void show(const GunArt& gun, const FittedArt& fitted, std::uint64_t nowMs);
  void hide();
  // What the picture is in has been hidden: what it shows is asked for again when it is back.
  void away() { onScreen_ = 0; }

 private:
  void hidePicture();
  void showPicture();
  bool present() const;
  enum class Attachment { ready, queued, failed };
  Attachment attach(std::uintptr_t panel);
  bool samePlace();
  void check(std::uint64_t nowMs);
  void say(const std::string& line) const { if (log_) log_(line); }

  HudFns fns_;
  std::uintptr_t base_;
  LogFn log_;
  Kind kind_;
  Names names_;

  std::uintptr_t picture_ = 0;  // the game's image widget
  std::uintptr_t panel_ = 0, shape_ = 0;
  bool visible_ = false;
  std::uint8_t onScreen_ = 0;
  int opacity_ = -1;
  FittedArt drawn_;
  const GunArt* drawnGun_ = nullptr;
  float drawnScale_ = 0;
  int attachFailures_ = 0;
  std::uint32_t paintsBefore_ = 0;
  std::uint64_t shownMs_ = 0;
  bool checked_ = false;

  bool pictureHidden_ = false;
  bool painted_ = false;  // this drawing has been
  std::uint64_t drawnMs_ = 0;  // when it was given to the shape
  static inline bool works_ = false;  // one has been painted since the game started
};
