#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/call.h"

// The game's own functions the guns are read with. Plain pointers so tests can stand in for
// them; addresses are absolute.
struct GunFns {
  std::uintptr_t (GAMEAPI *playerInventory)();
  std::uintptr_t (GAMEAPI *childrenOf)(std::uintptr_t map, const std::uint64_t* id);
  std::uintptr_t (GAMEAPI *pedWeapons)(std::uint32_t ped);
  std::uintptr_t (GAMEAPI *selected)(std::uintptr_t selection, std::uint32_t hand);
  std::uintptr_t (GAMEAPI *heldObject)(std::uint32_t ped, std::uint64_t hand);
  std::uintptr_t (GAMEAPI *weaponOfObject)(std::uint32_t object);
  const char* (GAMEAPI *words)(const std::uint32_t* table, std::uint32_t label, std::uint8_t final);  // or null
  std::uintptr_t playerPed = 0, objectPool = 0;
};

// Something inside a gun, as the inventory has it.
struct GunChild {
  std::uint32_t name = 0, category = 0, slot = 0;
  auto operator<=>(const GunChild&) const = default;
};

struct Gun {
  std::array<std::uint64_t, 2> id{};
  std::uint32_t name = 0, slot = 0, container = 0;
  std::vector<GunChild> children;
  std::uintptr_t info = 0;  // the game's record of this kind of gun
  bool operator==(const Gun&) const = default;
};

// The gun in the player's hand: what the weapon list says, and what is on the object itself.
struct HeldGun {
  std::uint32_t name = 0, label = 0;
  bool hasObject = false;
  struct Part {
    std::uint32_t name = 0, label = 0;
    bool operator==(const Part&) const = default;
  };
  std::vector<Part> parts;
  bool operator==(const HeldGun&) const = default;
};

// A gun in the player's inventory with the parts that are marked as fitted to it.
struct CarriedGun {
  std::array<std::uint64_t, 2> id{};
  std::uint32_t name = 0, slot = 0;
  bool atHand = false;    // on the player's body: in hand, on the back, in a holster
  bool equipped = false;  // the game's own rule for a gun that is with the player
  bool marked = false;    // the same mark its fitted parts have
  std::vector<std::uint32_t> parts;
  bool operator==(const CarriedGun&) const = default;
  int rank() const { return atHand * 4 + equipped * 2 + marked; }
};

// Game thread only.
class GunReader {
 public:
  using LogFn = std::function<void(const std::string&)>;
  GunReader(const GunFns& fns, LogFn log) : fns_(fns), log_(std::move(log)) {}

  // Reads everything and logs what is new or has changed.
  void tick();

  // Every name a picture of a gun or a part of one could go by, with what it is.
  const std::map<std::uint32_t, std::string>& known() const { return known_; }
  std::uint32_t inHand() const { return held_ ? held_->name : 0; }

  std::vector<Gun> readInventory(int& items) const;
  std::optional<HeldGun> readHeld() const;
  // All guns of these names the player's inventory lists.
  std::vector<CarriedGun> readGuns(std::span<const std::uint32_t> names) const;
  // The inventory's id of the gun in hand; zeros if there is none.
  std::array<std::uint64_t, 2> heldId() const;

 private:
  std::string wordsOf(std::uint32_t label) const;
  std::string called(std::uint32_t name) const;
  void logRecords(const Gun& g);

  GunFns fns_;
  LogFn log_;
  std::map<std::array<std::uint64_t, 2>, Gun> guns_;
  std::optional<HeldGun> held_;
  std::map<std::uint32_t, std::string> known_, words_;
  std::map<std::uint32_t, int> records_;  // logged, by category
  int lines_ = 0, items_ = -1;
};
