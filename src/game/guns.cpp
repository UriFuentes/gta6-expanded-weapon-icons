#include "game/guns.h"

#include <algorithm>
#include <cstdio>
#include <unordered_set>

#include "game/addresses.h"
#include "game/guarded.h"
#include "game/safe_mem.h"

namespace {

constexpr int kMaxDepth = 8;
constexpr std::size_t kMaxItems = 6000;
constexpr int kMaxLines = 600;
constexpr std::uint32_t kMaxParts = 32;

std::string hex(std::uint32_t v) {
  char b[12];
  std::snprintf(b, sizeof b, "%08X", v);
  return b;
}

std::string readString(std::uintptr_t at) {
  std::string s;
  char c = 0;
  while (s.size() < 100 && readAt(at + s.size(), c) && c) s += c;
  return s;
}

struct ItemData {
  std::uintptr_t info = 0;
  std::uint32_t name = 0, category = 0, slot = 0;
  std::array<std::uint64_t, 2> id{};
};

bool readItem(std::uintptr_t it, ItemData& d) {
  return it && readAt(it + item::kInfo, d.info) && d.info &&
         readAt(d.info + item_info::kName, d.name) &&
         readAt(d.info + item_info::kCategory, d.category) && readAt(it + item::kSlot, d.slot) &&
         readAt(it + item::kId, d.id);
}

struct Walk {
  const GunFns& fns;
  std::uintptr_t map = 0;
  std::vector<Gun> guns;
  std::unordered_set<std::uintptr_t> seen;

  void visit(std::uintptr_t container, std::size_t gun, int depth) {
    ItemData in;
    std::uintptr_t list = 0, items = 0;
    std::uint16_t count = 0;
    if (depth >= kMaxDepth || !readItem(container, in) || !in.id[0] || !in.id[1] ||
        !guardedCall(list, fns.childrenOf, map, in.id.data()) || !list ||
        !readAt(list + 0x08, items) || !readAt(list + 0x10, count))
      return;
    for (std::uint16_t i = 0; i < count && seen.size() < kMaxItems; ++i) {
      std::uintptr_t it = 0;
      ItemData d;
      if (!readAt(items + i * 8ull, it) || !it || !seen.insert(it).second || !readItem(it, d))
        continue;
      std::size_t inside = gun;
      if (d.category == category::kWeapon) {
        inside = guns.size();
        guns.push_back({d.id, d.name, d.slot, in.name, {}, d.info});
      } else if (gun != kNone) {
        guns[gun].children.push_back({d.name, d.category, d.slot});
      }
      visit(it, inside, depth + 1);
    }
  }
  static constexpr std::size_t kNone = ~std::size_t{0};
};

std::uint32_t labelOf(std::uintptr_t e) {
  std::uintptr_t info = 0, text = 0;
  std::uint32_t label = 0;
  if (readAt(e + entry::kInfo, info) && info && readAt(info + entry::kText, text) && text)
    readAt(text + entry::kLabel, label);
  return label;
}

}  // namespace

std::vector<Gun> GunReader::readInventory(int& items) const {
  std::uintptr_t inv = 0;
  Walk w{fns_};
  items = 0;
  if (!guardedCall(inv, fns_.playerInventory) || !inv ||
      !readAt(inv + inventory::kMap, w.map) || !w.map)
    return {};
  std::array<std::uintptr_t, inventory::kRootCount + 1> roots{};
  for (std::uint32_t i = 0; i < inventory::kRootCount; ++i)
    readAt(inv + inventory::kRoots + i * 8ull, roots[i]);
  readAt(w.map + inventory::kMapRoot, roots.back());
  for (std::uintptr_t r : roots)
    if (r && w.seen.insert(r).second) w.visit(r, Walk::kNone, 0);
  items = static_cast<int>(w.seen.size());
  for (Gun& g : w.guns) std::ranges::sort(g.children);
  return std::move(w.guns);
}

std::optional<HeldGun> GunReader::readHeld() const {
  std::uintptr_t ped = 0, weapons = 0, e = 0;
  std::uint32_t id = 0;
  HeldGun h;
  if (!readAt(fns_.playerPed, ped) || !ped || !readAt(ped + held::kPedId, id) ||
      !guardedCall(weapons, fns_.pedWeapons, id) || !weapons ||
      !guardedCall(e, fns_.selected, weapons + held::kSelection, 0u) || !e ||
      !readAt(e + entry::kName, h.name))
    return std::nullopt;
  h.label = labelOf(e);

  // The same steps the game takes at 0x02557070 to get from the hand to the gun in it.
  std::uintptr_t slot = 0, ref = 0, pool = 0, objects = 0, states = 0, gun = 0;
  std::uint32_t handle = 0, state = 0, mask = 0, stride = 0, object = 0, count = 0;
  if (!guardedCall(slot, fns_.heldObject, id, std::uint64_t{0}) || !readAt(slot, ref) || !ref ||
      !readAt(ref + held::kHandle, handle) || handle == held::kNoHandle ||
      !readAt(fns_.objectPool, pool) || !pool || !readAt(pool + held::kPoolObjects, objects) ||
      !objects || !readAt(pool + held::kPoolStates, states) ||
      !readAt(pool + held::kPoolMask, mask) || !readAt(pool + held::kPoolStride, stride))
    return h;
  const std::uint64_t index = handle & held::kNoHandle;
  if (!readAt(states + index * 4, state) || (~state & mask) != 0 ||
      (state & 0x7FE0000) != (handle & 0xFFFE0000) ||
      !readAt(objects + index * stride + held::kPedId, object) ||
      !guardedCall(gun, fns_.weaponOfObject, object) || !gun ||
      !readAt(gun + held::kPartCount, count) || count > kMaxParts)
    return h;
  h.hasObject = true;
  for (std::uint32_t i = 0; i < count; ++i) {
    std::uintptr_t part = 0;
    HeldGun::Part p;
    if (!readAt(gun + held::kParts + i * 8ull, part) || !part ||
        !readAt(part + entry::kName, p.name))
      continue;
    p.label = labelOf(part);
    h.parts.push_back(p);
  }
  return h;
}

std::string GunReader::wordsOf(std::uint32_t label) const {
  const std::uint32_t table[2]{0, 0xFFFFFFFF};
  const char* text = nullptr;
  if (!label || !fns_.words || !guardedCall(text, fns_.words, &table[0], label, std::uint8_t{0}) || !text)
    return {};
  return readString(reinterpret_cast<std::uintptr_t>(text));
}

std::string GunReader::called(std::uint32_t name) const {
  const auto w = words_.find(name);
  return hex(name) + (w == words_.end() ? "" : " \"" + w->second + "\"");
}

// The game's records of a few kinds of item, to find out where their labels and pictures are.
void GunReader::logRecords(const Gun& g) {
  const auto write = [this](std::uint32_t name, std::uint32_t category, std::uintptr_t info) {
    std::array<std::uint32_t, 48> raw{};
    if (records_[category] >= 2 || !readAt(info, raw)) return;
    ++records_[category];
    std::string s = "record of " + called(name) + " (category " + hex(category) + "):";
    for (std::uint32_t v : raw) s += ' ' + hex(v);
    log_(s);
  };
  write(g.name, category::kWeapon, g.info);
  std::uintptr_t inv = 0, map = 0, list = 0, items = 0;
  std::uint16_t count = 0;
  if (!guardedCall(inv, fns_.playerInventory) || !readAt(inv + inventory::kMap, map) ||
      !guardedCall(list, fns_.childrenOf, map, g.id.data()) || !readAt(list + 0x08, items) ||
      !readAt(list + 0x10, count))
    return;
  for (std::uint16_t i = 0; i < count; ++i) {
    std::uintptr_t it = 0;
    ItemData d;
    if (readAt(items + i * 8ull, it) && readItem(it, d)) write(d.name, d.category, d.info);
  }
}

void GunReader::tick() {
  const auto say = [this](const std::string& s) {
    if (lines_ < kMaxLines) log_(s);
    if (++lines_ == kMaxLines) log_("gun log full");
  };
  if (auto h = readHeld(); h != held_) {
    held_ = std::move(h);
    if (!held_) {
      say("in hand: cannot be read");
    } else {
      const auto learn = [this](std::uint32_t name, std::uint32_t label) {
        if (auto w = wordsOf(label); !w.empty()) words_[name] = std::move(w);
      };
      learn(held_->name, held_->label);
      std::string s = "in hand: " + called(held_->name) + ", label " + hex(held_->label);
      known_[held_->name] = "gun " + called(held_->name);
      if (!held_->hasObject) s += ", no weapon object";
      else s += ", " + std::to_string(held_->parts.size()) + " parts on the object";
      for (const auto& p : held_->parts) {
        learn(p.name, p.label);
        known_[p.name] = "part " + called(p.name);
        s += " | " + called(p.name) + " label " + hex(p.label);
      }
      say(s);
    }
  }

  int items = 0;
  const auto guns = readInventory(items);
  if ((items > 0) != (items_ > 0) || items_ < 0)
    say("inventory: " + std::to_string(items) + " items, " + std::to_string(guns.size()) + " guns");
  items_ = items;
  if (!items) return;
  std::map<std::array<std::uint64_t, 2>, Gun> now;
  for (const Gun& g : guns) {
    now[g.id] = g;
    known_.try_emplace(g.name, "gun " + called(g.name));
    for (const GunChild& c : g.children)
      if (c.category != category::kAmmo) known_.try_emplace(c.name, "part " + called(c.name));
    const auto old = guns_.find(g.id);
    if (old != guns_.end() && old->second == g) continue;
    std::string s = std::string(old == guns_.end() ? "gun " : "gun changed ") + called(g.name) +
                    " in " + hex(g.container) + "/" + hex(g.slot) + ", holds " +
                    std::to_string(g.children.size());
    for (const GunChild& c : g.children)
      s += " | " + called(c.name) + " slot " + hex(c.slot) +
           (c.category == category::kAmmo ? " ammo" : " category " + hex(c.category));
    say(s);
    logRecords(g);
  }
  for (const auto& [id, g] : guns_)
    if (!now.contains(id)) say("gun gone " + called(g.name));
  guns_ = std::move(now);
}
