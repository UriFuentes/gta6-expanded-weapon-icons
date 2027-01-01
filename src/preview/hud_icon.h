#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "game/addresses.h"
#include "game/guns.h"
#include "preview/gun_art.h"
#include "preview/picture_cover.h"

// Draws the parts fitted to the gun in hand over the game's picture of it at the top right of the
// HUD. UI thread only.
class HudIcon {
 public:
  using HeldFn = std::function<std::optional<HeldGun>()>;
  HudIcon(const HudFns& fns, HeldFn held, std::uintptr_t base, LogFn log)
      : cover_(fns, base, log, PictureCover::Kind::hud, hud::kGunPicture),
        held_(std::move(held)), base_(base), log_(std::move(log)) {}

  // `inside`: any widget of the HUD.
  void tick(std::uintptr_t inside, std::uint64_t nowMs);

 private:
  void search(std::uintptr_t inside, std::uint64_t nowMs);
  void lookAtGun(const GunArt& gun, std::uint64_t nowMs);
  void sayUnknown(std::uint64_t picture);
  void say(const std::string& line) const { if (log_) log_(line); }

  PictureCover cover_;
  HeldFn held_;
  std::uintptr_t base_;
  LogFn log_;

  std::vector<std::uintptr_t> todo_;
  std::size_t next_ = 0;
  std::uint64_t searchAgainMs_ = 0;

  const GunArt* gun_ = nullptr;    // whose picture is up
  FittedArt fitted_;               // what to draw for it
  std::uint64_t lookAgainMs_ = 0;
  std::string saidParts_;
  int partLines_ = 0;
  std::vector<std::uint64_t> unknown_;  // pictures without art, said in the log
};
