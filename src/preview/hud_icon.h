#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "game/guns.h"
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
  void (*setDrawing)(Drawing drawing);
  std::uint32_t (*paintCount)();
};

// Draws the parts fitted to the gun in hand over the game's picture of it at the top right of the
// HUD: one shape of our own, last in the panel that holds the picture. If a part takes the place of
// something in the picture, the shape is the whole gun and the picture is made transparent for as
// long as that shows. Apart from that and the panel's list of children the game's widgets are only
// read. UI thread only.
class HudIcon {
 public:
  using LogFn = std::function<void(const std::string&)>;
  using HeldFn = std::function<std::optional<HeldGun>()>;
  HudIcon(const HudFns& fns, HeldFn held, std::uintptr_t base, LogFn log)
      : fns_(fns), held_(std::move(held)), base_(base), log_(std::move(log)) {}

  // `inside`: any widget of the HUD.
  void tick(std::uintptr_t inside, std::uint64_t nowMs);

 private:
  bool isPicture(std::uintptr_t w) const;
  void search(std::uintptr_t inside, std::uint64_t nowMs);
  void lookAtGun(const GunArt& gun, std::uint64_t nowMs);
  void show(const GunArt& gun, std::uint64_t nowMs);
  void hide();
  void hidePicture();
  void showPicture();
  void sayUnknown(std::uint64_t picture);
  bool present() const;
  bool attach(std::uintptr_t panel);
  void check(std::uint64_t nowMs);
  void say(const std::string& line) const { if (log_) log_(line); }

  HudFns fns_;
  HeldFn held_;
  std::uintptr_t base_;
  LogFn log_;

  std::uintptr_t picture_ = 0;  // the game's image widget
  std::vector<std::uintptr_t> todo_;
  std::size_t next_ = 0;
  std::uint64_t searchAgainMs_ = 0;

  const GunArt* gun_ = nullptr;    // whose picture is up
  FittedArt fitted_;               // what to draw for it
  std::uint64_t lookAgainMs_ = 0;
  std::string saidParts_;
  int partLines_ = 0;
  std::vector<std::uint64_t> unknown_;  // pictures without art, said in the log

  std::uintptr_t panel_ = 0, shape_ = 0;
  bool visible_ = false;
  std::uint8_t onScreen_ = 0;
  int opacity_ = -1;
  FittedArt drawn_;
  float drawnScale_ = 0;
  int attachFailures_ = 0;
  std::uint32_t paintsBefore_ = 0;
  std::uint64_t shownMs_ = 0;
  bool checked_ = false;

  bool pictureHidden_ = false;
  std::int8_t pictureOpacity_ = -1;  // the game's own value while hidden
  bool painted_ = false;  // the shape has been seen to work: only then the picture may go
};
