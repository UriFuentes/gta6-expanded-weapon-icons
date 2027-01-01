#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/guns.h"
#include "preview/gun_art.h"
#include "preview/picture_cover.h"

// Draws the fitted parts over the pictures of the guns on the weapon wheel. What is fitted to a gun
// that is not in hand is only known from the marks in the inventory. Those are checked against the
// gun in hand, which is known from the gun itself; where they are wrong, as with a suppressor taken
// off for a while, the gun keeps what was seen on it. UI thread only, apart from seen().
class WheelIcons {
 public:
  struct Guns {
    std::function<std::vector<CarriedGun>(std::span<const std::uint32_t> names)> carried;
    std::function<std::optional<HeldGun>()> held;
    std::function<std::array<std::uint64_t, 2>()> heldId;
  };
  WheelIcons(const HudFns& fns, Guns guns, std::uintptr_t base, LogFn log);

  // One of the game's pictures is being redrawn: if it is on the wheel, that is how the wheel is
  // found. Any thread; changes nothing in the game.
  void seen(std::uintptr_t picture);
  // The wheel itself.
  void wheelIs(std::uintptr_t wheel) { seen_.store(wheel, std::memory_order_relaxed); }
  void tick(std::uint64_t nowMs);

 private:
  struct Slot {
    std::uintptr_t panel = 0;
    PictureCover cover;
    const GunArt* gun = nullptr;
    FittedArt fitted;
  };
  bool isWheel(std::uintptr_t w) const;
  // What the wheel is in, if it is one and everything up to that still has it as a child; or 0.
  std::uintptr_t rootOf(std::uintptr_t wheel) const;
  void leave(bool alive);
  void findPictures();
  void lookAtGuns(std::uint64_t nowMs);
  // What to draw for the guns of this kind, or nothing if that is not clear.
  FittedArt artFor(const GunArt& gun, std::span<const CarriedGun> carried);
  void compareWithHand(const std::optional<HeldGun>& held, std::span<const CarriedGun> carried,
                       std::uint64_t nowMs);
  // The parts themselves, where the inventory has only the number of a set.
  std::vector<std::uint32_t> markedOn(const CarriedGun& gun) const;
  // The same, or what was seen in hand if the marks are known to be wrong.
  std::vector<std::uint32_t> partsOf(const CarriedGun& gun) const;
  void noteHand(const std::optional<HeldGun>& held, std::uint64_t nowMs);
  void say(const std::string& line);

  HudFns fns_;
  Guns guns_;
  std::uintptr_t base_;
  LogFn log_;
  int lines_ = 0;

  std::atomic<std::uintptr_t> seen_{0};
  std::uintptr_t wheel_ = 0;
  bool up_ = false;
  std::vector<Slot> slots_;
  std::uint64_t findAgainMs_ = 0, lookAgainMs_ = 0;

  std::array<std::uint64_t, 2> heldId_{};
  const GunArt* heldGun_ = nullptr;
  FittedArt heldArt_;            // from the gun itself
  std::optional<HeldGun> lastHand_;
  std::optional<CarriedGun> lastMine_;  // the same gun in the inventory
  std::uint64_t handAgainMs_ = 0, changedMs_ = 0;  // when either of them last changed
  // Guns with wrong marks: those marks, and what was on the gun.
  struct Seen {
    std::vector<std::uint32_t> marked, onGun;
  };
  std::map<std::array<std::uint64_t, 2>, Seen> seenInHand_;
  // Sets the art file does not know, as seen on the gun in hand.
  std::map<std::uint32_t, std::vector<std::uint32_t>> learned_;
  std::map<std::string, std::string> said_;  // last line about each kind of gun
};
