#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "art.h"
#include "fake_ui.h"
#include "game/widgets.h"
#include "preview/wheel_icons.h"

namespace {

constexpr std::uint64_t kDuke = 0x8539528545AF0273, kRifle = 0x25224C982D7DCC10;
constexpr std::uint32_t kLong = 0x68553697, kShort = 0x91F589DF, kTrigger = 0xF1EEF8F5;
constexpr std::uint32_t kFixedStock = 0x0ACBC3F4, kMagpull = 0x950A6270;
constexpr std::uint32_t kShapeName = 0x57505601, kAmmoName = 0x3F051420;

struct World : FakeUi {
  std::uintptr_t root, middle, wheel, other;
  std::array<std::uintptr_t, 8> sectors, panels, pictures, ammo;
  std::vector<CarriedGun> carried;
  std::optional<HeldGun> held;
  std::array<std::uint64_t, 2> heldId{};
  std::vector<std::string> log;
  int asked = 0;
};
World* g = nullptr;

class WheelIconsTest : public ::testing::Test {
 protected:
  WheelIconsTest() {
    art();
    g = &world;
    ui = &world;
    world.root = make(rva::kPanelVtable, 1, {3840, 2160});
    world.middle = make(rva::kPanelVtable, 2, {1560, 1346});
    add(world.root, world.middle);
    build();
    putGun(0, duke());
    putGun(1, rifle());
    carry(duke(), 1, {kTrigger, kLong});
    carry(rifle(), 2, {kFixedStock, kMagpull});
  }
  static const GunArt& duke() { return *gunWithPicture(kDuke); }
  static const GunArt& rifle() { return *gunWithPicture(kRifle); }
  void build() {
    world.wheel = make(rva::kWheelVtable, wheel::kWheel, {1560, 1346});
    add(world.middle, world.wheel);
    for (std::uint32_t i = 0; i < 8; ++i) {
      world.sectors[i] = make(rva::kPanelVtable, 0x1000 + i, {396, 260});
      world.panels[i] = make(rva::kPanelVtable, wheel::kPanel, {380, 244});
      world.pictures[i] = make(rva::kImageVtable, wheel::kGunPicture, {0, 0});
      world.ammo[i] = make(rva::kPanelVtable, kAmmoName, {380, 244});
      add(world.wheel, world.sectors[i]);
      add(world.sectors[i], world.panels[i]);
      add(world.panels[i], world.pictures[i]);
      add(world.panels[i], world.ammo[i]);
      put(world.pictures[i], widget::kMargins, std::array{5.f, 6.f, 7.f, 8.f});
      put(world.pictures[i], widget::kSizeModes, std::array{2u, 2u});
      put(world.pictures[i], widget::kHAlign, std::array{1u, 1u});
    }
  }
  void putGun(int slot, const GunArt& gun) {
    put(world.pictures[slot], widget::kPicture, gun.wheel.picture);
    put(world.pictures[slot], widget::kSize, std::array{gun.wheel.width * 0.64f, 256 * 0.64f});
  }
  CarriedGun& carry(const GunArt& gun, std::uint64_t id, std::vector<std::uint32_t> parts) {
    return world.carried.emplace_back(CarriedGun{{id, id}, gun.item, 0, false, true, true, std::move(parts)});
  }
  void holdInHand(const GunArt& gun, std::uint64_t id, std::vector<std::uint32_t> parts) {
    world.heldId = {id, id};
    HeldGun h{.name = gun.weapon, .hasObject = true};
    for (std::uint32_t p : parts) h.parts.push_back({p, 0});
    world.held = h;
  }
  void run(int ms = 400) { for (int i = 0; i < ms; i += 16) icons.tick(now += 16); }
  void open() { icons.seen(world.pictures[3]); run(); }
  std::uintptr_t shape(int slot) const { return widgets::childNamed(world.panels[slot], kShapeName); }
  bool shown(int slot) const { return shape(slot) && widgets::isShown(shape(slot)); }
  int opacity(int slot) const { return seenOpacity(world.pictures[slot]); }
  bool logged(const std::string& s) const {
    return std::ranges::any_of(world.log, [&](const std::string& l) { return l.find(s) != std::string::npos; });
  }
  static Drawing want(const GunArt& gun, std::vector<std::uint32_t> parts) {
    return drawInBox(gun, wholeArt(gun, fittedArt(gun, parts)), gun.wheel.width * 0.64f, 256 * 0.64f);
  }

  World world;
  std::uint64_t now = 100000;
  WheelIcons icons{fakeFns(),
                   {[](std::span<const std::uint32_t> names) {
                      ++g->asked;
                      auto v = g->carried;
                      std::erase_if(v, [&](const CarriedGun& c) { return std::ranges::find(names, c.name) == names.end(); });
                      return v;
                    },
                    [] { return g->held; }, [] { return g->heldId; }},
                   kBase,
                   [](const std::string& s) { g->log.push_back(s); }};
};

}  // namespace

TEST_F(WheelIconsTest, DrawsWhatIsFittedToEachGun) {
  open();
  ASSERT_TRUE(shown(0) && shown(1));
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kLong}));
  EXPECT_EQ(opacity(0), 0);
  EXPECT_EQ(world.drawingOf[shape(1)], want(rifle(), {kFixedStock, kMagpull}));
  EXPECT_EQ(opacity(1), 0);  // the whole gun instead of it
  EXPECT_EQ(world.made, 2);
  EXPECT_EQ(world.heap, 0);
  // Over the picture and under the ammunition, in the same place.
  EXPECT_EQ(widgets::childrenOf(world.panels[0]), (std::vector{world.pictures[0], shape(0), world.ammo[0]}));
  EXPECT_EQ(get<std::uint64_t>(shape(0), widget::kFixedSize), get<std::uint64_t>(world.pictures[0], widget::kSize));
  EXPECT_EQ((get<std::array<float, 4>>(shape(0), widget::kMargins)), (std::array{5.f, 6.f, 7.f, 8.f}));
  EXPECT_EQ((get<std::array<std::uint32_t, 2>>(shape(0), widget::kHAlign)), (std::array{1u, 1u}));
  EXPECT_EQ((get<std::array<std::uint32_t, 2>>(shape(0), widget::kSizeModes)), (std::array{0u, 0u}));
}

TEST_F(WheelIconsTest, DoesNothingWithNothingNew) {
  open();
  const int touches = world.touches, drawings = world.drawings;
  run(2000);
  EXPECT_EQ(world.touches, touches);
  EXPECT_EQ(world.drawings, drawings);
}

TEST_F(WheelIconsTest, FindsTheWheelOnlyFromAPictureOnIt) {
  const auto loose = make(rva::kImageVtable, wheel::kGunPicture, {164, 164});
  const auto centre = make(rva::kPanelVtable, wheel::kPanel, {216, 216});
  add(centre, loose);
  add(world.middle, centre);
  for (auto w : {loose, world.ammo[0], world.wheel, std::uintptr_t{0x1234}}) icons.seen(w);
  run();
  EXPECT_TRUE(world.log.empty());
  EXPECT_EQ(world.made + world.asked, 0);
  icons.wheelIs(world.wheel);  // or when the wheel itself says so
  run();
  EXPECT_TRUE(shown(0));
}

TEST_F(WheelIconsTest, LeavesEverythingAloneWhileTheWheelIsDown) {
  put(world.wheel, widget::kShown, std::uint8_t{0});
  open();
  EXPECT_EQ(world.made + world.asked + world.touches, 0);
  put(world.wheel, widget::kShown, std::uint8_t{1});
  run();
  EXPECT_TRUE(shown(0));
  const int asked = world.asked, repaints = world.repaints;
  put(world.wheel, widget::kShown, std::uint8_t{0});
  run();
  EXPECT_EQ(world.asked, asked);
  put(world.wheel, widget::kShown, std::uint8_t{1});
  run();
  EXPECT_EQ(world.repaints, repaints + 2);  // what was asked for meanwhile may have been lost
}

TEST_F(WheelIconsTest, FollowsTheGunInTheSlot) {
  open();
  putGun(1, duke());  // the next one in this slot
  icons.tick(now += 16);
  EXPECT_EQ(opacity(1), 0);
  EXPECT_EQ(world.drawingOf[shape(1)], want(duke(), {kTrigger, kLong}));
  put(world.pictures[1], widget::kPicture, std::uint64_t{0x1122});  // not a gun
  icons.tick(now += 16);
  EXPECT_FALSE(shown(1));
  world.carried[0].parts = {kTrigger, kShort};
  run();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kShort}));
}

// As in the recording of 2027-01-01: for another gun in the slot the game makes the picture invisible,
// puts it in its place and fades it in.
TEST_F(WheelIconsTest, FadesInWithTheNextGunWithoutThePlainOneShowing) {
  open();
  ASSERT_EQ(opacity(1), 0);
  const std::uintptr_t picture = world.pictures[1];
  const auto& vatra = *std::ranges::find(art(), std::string("BZI Vatra"), [](const GunArt& x) { return std::string(x.name); });
  carry(vatra, 5, {0x2734929A});
  putGun(1, vatra);
  for (int v : {0, 0, 0, 20, 60, 100}) {
    put(picture, widget::kOpacity, static_cast<std::int8_t>(v));
    run(1);
    EXPECT_EQ(get<std::int8_t>(picture, widget::kOpacity), v);  // the game's own, as it left it
    EXPECT_EQ(opacity(1), 0) << v;
    EXPECT_EQ(widgets::opacityOf(shape(1)), v);
  }
  EXPECT_EQ(world.drawingOf[shape(1)], want(vatra, withoutKits(world.carried.back().parts)));
  // And back to one without anything to draw: the game's picture, faded in by the game.
  world.carried.back().parts.clear();
  put(picture, widget::kOpacity, std::int8_t{0});
  run();
  EXPECT_FALSE(shown(1));
  EXPECT_FALSE(world.hidden.contains(picture));
  EXPECT_EQ(get<std::int8_t>(picture, widget::kOpacity), 0);
}

TEST_F(WheelIconsTest, TakesTheGunThatIsWithThePlayer) {
  carry(duke(), 9, {kShort}).equipped = false;  // another one left somewhere
  open();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kLong}));
  world.carried.back().atHand = true;  // now it is that one
  run();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kShort}));
}

TEST_F(WheelIconsTest, DrawsNothingIfItIsNotClearWhichGunItIs) {
  carry(duke(), 9, {kShort});
  open();
  EXPECT_FALSE(shown(0));
  EXPECT_TRUE(shown(1));
  EXPECT_TRUE(logged("not clear"));
  world.carried.back().parts = {kLong};  // two that look the same are no problem
  run();
  EXPECT_TRUE(shown(0));
}

TEST_F(WheelIconsTest, BelievesTheGunInHandMoreThanTheInventory) {
  holdInHand(duke(), 1, {kTrigger, kLong});
  open();
  EXPECT_TRUE(shown(0) && shown(1));
  holdInHand(duke(), 1, {kTrigger, kShort});
  run();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kShort}));
  EXPECT_TRUE(shown(1));  // the one may just be later than the other
  run(1200);
  EXPECT_TRUE(shown(0) && shown(1));
  EXPECT_TRUE(logged("other parts on the"));
  world.held.reset(), world.heldId = {};  // put away it still has what was seen on it
  run(1500);
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kShort}));
  EXPECT_TRUE(shown(1));
  world.carried[0].parts = {kTrigger};  // until something is changed
  run();
  EXPECT_FALSE(shown(0));
  world.carried[0].parts = {kTrigger, kLong};
  holdInHand(duke(), 1, {kTrigger, kLong});
  run();
  world.held.reset(), world.heldId = {};
  run();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kLong}));
}

// As in a log of 2027-01-01: the same parts, listed in another order, and then no gun in hand.
TEST_F(WheelIconsTest, TheOrderOfThePartsDoesNotMatter) {
  holdInHand(duke(), 1, {kLong, kTrigger});
  open();
  run(3000);
  EXPECT_FALSE(logged("other parts on the"));
  EXPECT_TRUE(shown(0) && shown(1));
  world.held.reset(), world.heldId = {};
  run(3000);
  EXPECT_TRUE(shown(0) && shown(1));
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kLong}));
}

TEST_F(WheelIconsTest, AShortLookAtTheWheelIsEnoughForTheGunInHand) {
  holdInHand(duke(), 1, {kTrigger, kShort});
  run(2000);  // in hand for a while with the wheel down
  icons.seen(world.pictures[3]);
  run(200);
  world.held.reset(), world.heldId = {};
  run();
  EXPECT_EQ(world.drawingOf[shape(0)], want(duke(), {kTrigger, kShort}));
}

TEST_F(WheelIconsTest, ChecksTheGunInHandWhenItIsNotOnTheWheel) {
  putGun(0, rifle());
  holdInHand(duke(), 1, {kShort});
  open();
  run(1500);
  EXPECT_TRUE(logged("other parts on the"));
  EXPECT_TRUE(shown(0));
}

// As in the game on 2027-01-01: every unique gun holds a single item, the number of its set.
TEST_F(WheelIconsTest, DrawsAUniqueGunFromTheNumberOfItsSet) {
  constexpr std::uint32_t kSan4SanSet = 0x1EAC0CE3;
  const auto u = std::ranges::find(allPaintedGuns(), std::string("San4San Gorse 425"),
                                   [](const PaintedGun& p) { return std::string(p.art.name); });
  ASSERT_NE(u, allPaintedGuns().end());
  const GunArt& gorse = *u->gun;
  const std::vector<std::uint32_t> parts(u->kit.begin(), u->kit.end());
  putGun(2, gorse);
  carry(gorse, 3, {kSan4SanSet}).atHand = true;
  open();
  ASSERT_TRUE(shown(2));
  EXPECT_EQ(world.drawingOf[shape(2)], want(gorse, parts));
  EXPECT_EQ(opacity(2), 0);
  EXPECT_TRUE(logged("1EAC0CE3, San4San Gorse 425, its own paint"));
  // In hand, where it has the parts themselves, it is the same gun, even if the id is another one.
  holdInHand(gorse, 77, parts);
  run(1500);
  EXPECT_TRUE(logged("in hand equipped"));
  EXPECT_FALSE(logged("other parts on the"));
  EXPECT_TRUE(shown(0) && shown(1) && shown(2));
  // Marks that turn out wrong on a normal gun say nothing against it.
  world.carried[0].atHand = true;
  holdInHand(duke(), 1, {kShort});
  run(1500);
  EXPECT_TRUE(logged("other parts on the"));
  EXPECT_TRUE(shown(1) && shown(2));
}

TEST_F(WheelIconsTest, LearnsAnUnknownSetFromTheGunInHand) {
  constexpr std::uint32_t kVariant = 0x599A84FE;  // the Duval Signature ES9, as in a log
  const auto& es9 = *std::ranges::find(art(), std::string("Girardi ES9"), [](const GunArt& x) { return std::string(x.name); });
  const std::vector<std::uint32_t> parts{0x245634F2, 0x5987EB56, 0xEEC89F67, 0x3C7FCAB1,
                                         0xEE48726A, 0x798CF3EB, 0x03B35814, 0xD9E83DC4};
  putGun(2, es9);
  carry(es9, 3, {kVariant}).atHand = true;
  open();
  EXPECT_FALSE(shown(2));
  holdInHand(es9, 3, parts);
  run(1500);
  EXPECT_EQ(world.drawingOf[shape(2)], want(es9, parts));
  EXPECT_FALSE(logged("other parts on the"));
  EXPECT_TRUE(shown(0) && shown(1));
  holdInHand(duke(), 1, {kTrigger, kLong});  // and it stays known with another gun in hand
  run(1500);
  EXPECT_TRUE(shown(2));
  EXPECT_EQ(world.drawingOf[shape(2)], want(es9, parts));
}

TEST_F(WheelIconsTest, KeepsThePictureUntilTheGunIsPainted) {
  world.paints = false;
  open();
  EXPECT_EQ(opacity(1), 100);
  EXPECT_TRUE(logged("NOT painted"));
}

TEST_F(WheelIconsTest, TouchesNothingOfAWheelThatIsGone) {
  open();
  const auto old = world.pictures;
  const auto oldWheel = world.wheel;
  // Taken out of its parent; its memory still looks the same, as it does after being freed.
  put(world.middle, widget::kChildCount, 0u);
  const int touches = world.touches;
  run();
  EXPECT_EQ(world.touches, touches);
  EXPECT_TRUE(world.drawingOf.empty());
  build();
  putGun(0, duke());
  put(world.middle, widget::kChildCount, 1u);
  open();
  EXPECT_TRUE(shown(0));
  EXPECT_EQ(world.made, 3);
  EXPECT_NE(world.wheel, oldWheel);
  EXPECT_FALSE(world.hidden.contains(old[1]));  // something else may be there now
}

TEST_F(WheelIconsTest, GivesThePicturesBackWhenAnotherWheelTakesOver) {
  open();
  const auto old = world.pictures;
  ASSERT_EQ(opacity(1), 0);
  build();
  open();
  EXPECT_EQ(seenOpacity(old[1]), 100);
}

// Not a check: how long the work takes, on this computer.
TEST_F(WheelIconsTest, DISABLED_Timing) {
  using Clock = std::chrono::steady_clock;
  const auto us = [](Clock::duration d) { return std::chrono::duration<double, std::micro>(d).count(); };
  for (int i = 0; i < 8; ++i) putGun(i, i % 2 ? rifle() : duke());
  open();
  auto t = Clock::now();
  for (int i = 0; i < 50000; ++i) icons.tick(now += 16);
  std::printf("a frame with the wheel up: %.2f us\n", us(Clock::now() - t) / 50000);
  put(world.wheel, widget::kShown, std::uint8_t{0});
  t = Clock::now();
  for (int i = 0; i < 50000; ++i) icons.tick(now += 16);
  std::printf("with the wheel down: %.2f us\n", us(Clock::now() - t) / 50000);
  t = Clock::now();
  for (int i = 0; i < 50000; ++i) icons.seen(world.ammo[0]);
  std::printf("another picture redrawn: %.3f us\n", us(Clock::now() - t) / 50000);
}
