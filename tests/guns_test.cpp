#include <gtest/gtest.h>

#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "game/addresses.h"
#include "game/guns.h"

namespace {

using Buf = std::vector<std::uint8_t>;
template <class T>
void put(Buf& b, std::size_t at, T v) { std::memcpy(b.data() + at, &v, sizeof v); }
std::uintptr_t at(const Buf& b) { return reinterpret_cast<std::uintptr_t>(b.data()); }

constexpr std::uint32_t kPart = 0x77;

struct Fake {
  static inline Fake* now = nullptr;
  Buf inv = Buf(0x400), map = Buf(0x100), ped = Buf(0x100), weapons = Buf(0x1500);
  Buf pool = Buf(0x40), objects = Buf(0x400), ref = Buf(0x20), gunObject = Buf(0x100);
  std::vector<std::uint32_t> states = std::vector<std::uint32_t>(8);
  std::uintptr_t pedPtr = at(ped), poolPtr = at(pool), refPtr = 0, selected = 0;
  std::deque<Buf> store;
  std::map<std::uint64_t, std::vector<std::uintptr_t>> children;
  std::map<std::uint64_t, Buf> lists;
  std::map<std::uint32_t, std::string> text;
  std::uint64_t nextId = 1;
  std::map<std::uint64_t, std::uintptr_t> items;
  std::vector<std::uintptr_t> gunList;
  Buf places = Buf(0x100), place = Buf(0x40);
  std::vector<std::string> log;

  Fake() {
    now = this;
    put(inv, inventory::kMap, at(map));
    put(ped, held::kPedId, std::uint32_t{42});
    put(pool, held::kPoolObjects, at(objects));
    put(pool, held::kPoolStride, std::uint32_t{0x100});
    put(pool, held::kPoolStates, reinterpret_cast<std::uintptr_t>(states.data()));
    put(pool, held::kPoolMask, std::uint32_t{0x8000000});
  }
  Fake(const Fake&) = delete;

  std::uint64_t add(std::uint64_t parent, std::uint32_t name, std::uint32_t category,
                    std::uint32_t slot = 0) {
    Buf& info = store.emplace_back(0x100);
    put(info, item_info::kName, name);
    put(info, item_info::kCategory, category);
    Buf& it = store.emplace_back(0x80);
    const std::uint64_t id = nextId++;
    items[id] = at(it);
    if (parent) put(it, item::kParent, items[parent]);
    put(it, item::kId, id);
    put(it, item::kId + 8, ~id);
    put(it, item::kInfo, at(info));
    put(it, item::kSlot, slot);
    if (parent) children[parent].push_back(at(it));
    else put(inv, inventory::kRoots, at(it));
    return id;
  }
  std::uintptr_t entryNamed(std::uint32_t name, std::uint32_t label) {
    Buf& words = store.emplace_back(0x60);
    put(words, entry::kLabel, label);
    Buf& info = store.emplace_back(0x20);
    put(info, entry::kText, at(words));
    Buf& e = store.emplace_back(0x30);
    put(e, entry::kName, name);
    put(e, entry::kInfo, at(info));
    return at(e);
  }
  void mark(std::uint64_t id) { *reinterpret_cast<std::uint8_t*>(items[id] + item::kMarks) |= item::kFitted; }
  void listGuns(const std::vector<std::uint64_t>& ids) {
    gunList.clear();
    for (std::uint64_t id : ids) gunList.push_back(items[id]);
    put(inv, inventory::kOwner, std::uint32_t{7});
    put(inv, inventory::kGuns, reinterpret_cast<std::uintptr_t>(gunList.data()));
    put(inv, inventory::kGunCount, static_cast<std::uint32_t>(gunList.size()));
  }
  // The gun in the right hand, and one on the back.
  void onBody(std::uint64_t hand, std::uint64_t back) {
    put(weapons, held::kSelection + held::kSelectedId, std::array{hand, ~hand});
    for (std::uint32_t i = 0; i < held::kPlaceCount; ++i)
      put(weapons, held::kSelection + held::kPlaceIndex + i, std::uint8_t{0xFF});
    put(weapons, held::kSelection + held::kPlaceIndex + 4, std::uint8_t{1});
    put(weapons, held::kSelection + held::kPlaces, at(places));
    put(places, 8, at(place));
    put(place, held::kPlaceId, std::array{back, ~back});
  }
  // Puts a gun with these parts in the player's hand.
  void hold(std::uint32_t name, std::uint32_t label, std::vector<std::uintptr_t> parts) {
    selected = entryNamed(name, label);
    refPtr = at(ref);
    put(ref, held::kHandle, std::uint32_t{0x40000 | 2});
    states[2] = 0x8000000 | 0x40000;
    put(objects, 2 * 0x100 + held::kPedId, std::uint32_t{99});
    put(gunObject, held::kPartCount, static_cast<std::uint32_t>(parts.size()));
    for (std::size_t i = 0; i < parts.size(); ++i) put(gunObject, held::kParts + 8 * i, parts[i]);
  }
  GunReader reader(bool words = true) {
    GunFns fns{
        [] { return at(now->inv); },
        [](std::uintptr_t, const std::uint64_t* id) -> std::uintptr_t {
          const auto c = now->children.find(id[0]);
          if (c == now->children.end()) return 0;
          Buf& l = now->lists[id[0]];
          l.assign(0x18, 0);
          put(l, 0x08, reinterpret_cast<std::uintptr_t>(c->second.data()));
          put(l, 0x10, static_cast<std::uint16_t>(c->second.size()));
          return at(l);
        },
        [](std::uint32_t id) { return id == 42 ? at(now->weapons) : 0; },
        [](std::uintptr_t s, std::uint32_t) {
          return s == at(now->weapons) + held::kSelection ? now->selected : 0;
        },
        [](std::uint32_t, std::uint64_t) { return reinterpret_cast<std::uintptr_t>(&now->refPtr); },
        [](std::uint32_t id) { return id == 99 ? at(now->gunObject) : 0; },
        [](const std::uint32_t*, std::uint32_t label, std::uint8_t) -> const char* {
          const auto t = now->text.find(label);
          return t == now->text.end() ? nullptr : t->second.c_str();
        },
        reinterpret_cast<std::uintptr_t>(&pedPtr), reinterpret_cast<std::uintptr_t>(&poolPtr)};
    if (!words) fns.words = nullptr;
    return GunReader(fns, [this](const std::string& s) { log.push_back(s); });
  }
  bool logged(const std::string& part) const {
    for (const auto& l : log)
      if (l.find(part) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST(Guns, FindsWhatIsInsideEachGunAndNothingElse) {
  Fake f;
  const auto root = f.add(0, 1, 5), rack = f.add(root, 0xAAAA, 5);
  const auto rifle = f.add(rack, 0x100, category::kWeapon, 7);
  f.add(rack, 0x999, 5);
  const auto scope = f.add(rifle, 0x201, kPart, 11);
  f.add(scope, 0x202, kPart, 12);  // a part on a part
  f.add(rifle, 0x300, category::kAmmo, 13);
  f.add(rack, 0x101, category::kWeapon, 8);
  int items = 0;
  const auto guns = f.reader().readInventory(items);
  ASSERT_EQ(guns.size(), 2u);
  EXPECT_EQ(items, 8);
  EXPECT_EQ(guns[0].name, 0x100u);
  EXPECT_EQ(guns[0].container, 0xAAAAu);
  EXPECT_EQ(guns[0].slot, 7u);
  EXPECT_EQ(guns[0].children, (std::vector<GunChild>{{0x201, kPart, 11}, {0x202, kPart, 12},
                                                     {0x300, category::kAmmo, 13}}));
  EXPECT_EQ(guns[1].name, 0x101u);
  EXPECT_TRUE(guns[1].children.empty());
}

TEST(Guns, ReadsThePartsOnTheGunInHand) {
  Fake f;
  f.text[0x501] = "Duke 556";
  f.hold(0x100, 0x501, {f.entryNamed(0x201, 0x502), f.entryNamed(0x203, 0)});
  const auto h = f.reader().readHeld();
  ASSERT_TRUE(h);
  EXPECT_EQ(h->name, 0x100u);
  EXPECT_TRUE(h->hasObject);
  EXPECT_EQ(h->parts, (std::vector<HeldGun::Part>{{0x201, 0x502}, {0x203, 0}}));
  auto r = f.reader();
  r.tick();
  EXPECT_TRUE(f.logged("in hand: 00000100 \"Duke 556\""));
  EXPECT_TRUE(r.known().contains(0x203));
  EXPECT_EQ(r.inHand(), 0x100u);
}

TEST(Guns, WorksWithoutTheWords) {
  Fake f;
  f.text[0x501] = "Duke 556";
  f.hold(0x100, 0x501, {f.entryNamed(0x201, 0x502)});
  auto r = f.reader(false);
  r.tick();
  EXPECT_TRUE(f.logged("in hand: 00000100, label 00000501"));
  EXPECT_TRUE(r.known().contains(0x201));
}

TEST(Guns, AStaleHandleMeansNoObject) {
  Fake f;
  f.hold(0x100, 0, {f.entryNamed(0x201, 0)});
  f.states[2] = 0x8000000 | 0x60000;  // the place has been used again since
  const auto h = f.reader().readHeld();
  ASSERT_TRUE(h);
  EXPECT_FALSE(h->hasObject);
  EXPECT_TRUE(h->parts.empty());
}

TEST(Guns, LogsAGunAgainOnlyWhenItChanges) {
  Fake f;
  const auto root = f.add(0, 1, 5), gun = f.add(root, 0x100, category::kWeapon);
  auto r = f.reader();
  r.tick();
  EXPECT_TRUE(f.logged("inventory: 2 items, 1 guns"));
  EXPECT_TRUE(f.logged("record of 00000100"));
  const auto before = f.log.size();
  r.tick();
  EXPECT_EQ(f.log.size(), before);
  f.add(gun, 0x201, kPart, 11);
  r.tick();
  EXPECT_TRUE(f.logged("gun changed 00000100"));
  EXPECT_TRUE(f.logged("00000201 slot 0000000B category 00000077"));
  EXPECT_TRUE(f.logged("record of 00000201"));
  EXPECT_TRUE(r.known().contains(0x201));
}

TEST(Guns, SurvivesNothingBeingThere) {
  Fake f;
  f.pedPtr = 0;
  put(f.inv, inventory::kMap, std::uintptr_t{0});
  auto r = f.reader();
  r.tick();
  EXPECT_FALSE(f.logged("gun "));
  EXPECT_EQ(r.inHand(), 0u);
}

TEST(Guns, ReadsWhatIsMarkedAsFittedOnEachGun) {
  Fake f;
  const auto loadout = f.add(0, 1, 5);
  const auto rifle = f.add(loadout, 0x100, category::kWeapon, inventory::kOwnedWeapons);
  const auto scope = f.add(rifle, 0x201, kPart, 11), other = f.add(rifle, 0x202, kPart, 11);
  const auto onScope = f.add(scope, 0x203, kPart, 12), onOther = f.add(other, 0x204, kPart, 12);
  const auto ammo = f.add(rifle, 0x300, category::kAmmo, 13);
  const auto second = f.add(loadout, 0x100, category::kWeapon, 99);
  const auto pistol = f.add(loadout, 0x101, category::kWeapon, inventory::kOwnedWeapons);
  for (auto id : {rifle, scope, onScope, onOther, ammo}) f.mark(id);
  f.listGuns({rifle, second, pistol});
  f.onBody(second, rifle);
  const std::uint32_t want[]{0x100};
  auto guns = f.reader().readGuns(want);
  ASSERT_EQ(guns.size(), 2u);  // the pistol was not asked for
  EXPECT_EQ(guns[0].parts, (std::vector<std::uint32_t>{0x201, 0x203}));  // nothing on a part that is off
  EXPECT_TRUE(guns[0].marked && guns[0].atHand && guns[0].equipped);
  EXPECT_TRUE(guns[1].parts.empty() && guns[1].atHand && !guns[1].marked && !guns[1].equipped);
  EXPECT_EQ(f.reader().heldId(), guns[1].id);
  *reinterpret_cast<std::uint32_t*>(f.items[second] + item::kWith) = 7;
  EXPECT_TRUE(f.reader().readGuns(want)[1].equipped);
}

TEST(Guns, ReadsNoGunsFromABrokenInventory) {
  Fake f;
  const auto rifle = f.add(f.add(0, 1, 5), 0x100, category::kWeapon, inventory::kOwnedWeapons);
  const std::uint32_t want[]{0x100};
  EXPECT_TRUE(f.reader().readGuns(want).empty());
  f.listGuns({rifle});
  f.gunList[0] = 0x123456789000;
  EXPECT_TRUE(f.reader().readGuns(want).empty());
  put(f.inv, inventory::kGunCount, 0xFFFFFFFFu);
  EXPECT_TRUE(f.reader().readGuns(want).empty());
}
