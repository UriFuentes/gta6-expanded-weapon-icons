#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

#include "game/addresses.h"
#include "game/widgets.h"
#include "art.h"
#include "preview/hud_icon.h"

namespace {

constexpr std::uintptr_t kBase = 0x7000000000;
constexpr std::uint64_t kDuke = 0x8539528545AF0273, kMediator = 0x7391AC4D9546628D,
                        kOther = 0x1122334455667788, kRifle = 0x25224C982D7DCC10;
constexpr std::uint32_t kRifleGun = 0x90B5D44C, kPistolBarrel = 0x0D9EE64F, kFixedStock = 0x0ACBC3F4,
                        kRail = 0x390B62C5, kScope = 0xC46E2FAE, kMagpull = 0x950A6270;
constexpr std::uint32_t kDukeGun = 0x62FDA717, kLong = 0x68553697, kShort = 0x91F589DF;
constexpr std::uint32_t kFrame = 0x9BA8CBFE, kSight = 0x79C256CF, kSlide = 0xD2E336FE;

template <class T>
void put(std::uintptr_t w, std::size_t at, T v) { std::memcpy(reinterpret_cast<void*>(w + at), &v, sizeof v); }
template <class T>
T get(std::uintptr_t w, std::size_t at) { T v; std::memcpy(&v, reinterpret_cast<void*>(w + at), sizeof v); return v; }
std::uintptr_t u(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

struct World {
  std::deque<std::vector<std::uint8_t>> widgets;
  std::deque<std::vector<std::uintptr_t>> lists;
  int heap = 0, made = 0, drawings = 0, repaints = 0;
  bool canInsert = true, paints = true;
  int colours = 0;
  Drawing drawing;
  std::optional<HeldGun> held;
  std::vector<std::string> log;
  std::uintptr_t root, minimap, group, control, panel, picture;
};
World* g = nullptr;

std::uintptr_t make(std::uint32_t cls, std::uint32_t name, std::array<float, 2> size) {
  const auto w = u(g->widgets.emplace_back(0x200).data());
  put(w, 0, kBase + cls);
  put(w, widget::kNameHash, name);
  put(w, widget::kSize, size);
  put(w, widget::kShown, std::uint8_t{1});
  put(w, widget::kOpacity, std::int8_t{100});
  return w;
}
void add(std::uintptr_t panel, std::uintptr_t child, std::uint32_t spare = 0) {
  const auto n = get<std::uint32_t>(panel, widget::kChildCount);
  auto& l = g->lists.emplace_back(n + 1 + spare);
  if (n) std::memcpy(l.data(), reinterpret_cast<void*>(get<std::uintptr_t>(panel, widget::kChildren)), n * 8ull);
  l[n] = child;
  put(panel, widget::kChildren, u(l.data()));
  put(panel, widget::kChildCount, n + 1);
  put(panel, widget::kChildCapacity, n + 1 + spare);
  put(child, widget::kParent, panel);
}

HudFns fns() {
  return {[]() -> void* { ++g->made; return reinterpret_cast<void*>(make(rva::kShapeVtable, 0, {})); },
          [](void* panel, void* child, std::uint32_t) -> std::uint8_t {
            EXPECT_EQ(g->heap, 1);
            const auto n = get<std::uint32_t>(u(panel), widget::kChildCount);
            if (!g->canInsert) return 0;
            EXPECT_LT(n, get<std::uint32_t>(u(panel), widget::kChildCapacity));
            put(get<std::uintptr_t>(u(panel), widget::kChildren), n * 8, u(child));
            put(u(panel), widget::kChildCount, n + 1);
            put(u(child), widget::kParent, u(panel));
            return 1;
          },
          [](void*, std::uint32_t f) {
            g->repaints += f == widget::kDirtyShape && g->paints;
            g->colours += f == widget::kDirtyColour;
          },
          [](void* w, std::uint8_t v) { put(u(w), widget::kShown, v); },
          [](void*) {},
          [](void* saved, std::uint32_t) -> void* { ++g->heap; put(u(saved), 0, std::uintptr_t{5}); return nullptr; },
          [](std::uintptr_t saved) { --g->heap; EXPECT_EQ(saved, 5u); },
          [](std::uint64_t, std::uint64_t n) -> void* { return g->lists.emplace_back(n / 8).data(); },
          [](std::uintptr_t) { return true; },
          [](Drawing d) { g->drawing = std::move(d); ++g->drawings; },
          [] { return static_cast<std::uint32_t>(g->repaints); }};
}

HeldGun gun(std::uint32_t name, std::vector<std::uint32_t> parts, bool object = true) {
  HeldGun h{.name = name, .hasObject = object};
  for (std::uint32_t p : parts) h.parts.push_back({p, 0});
  return h;
}

class HudIconTest : public ::testing::Test {
 protected:
  HudIconTest() {
    art();
    g = &world;
    world.root = make(rva::kPanelVtable, 1, {3840, 2160});
    world.minimap = make(0x1234, 2, {500, 500});
    world.group = make(rva::kPanelVtable, 0x8EB61EEF, {416, 190});
    world.control = make(rva::kPanelVtable, 0xF0EB7183, {416, 190});
    world.panel = make(rva::kPanelVtable, 0x7EF48C91, {384, 96});
    world.picture = make(rva::kImageVtable, 0xFDFA48E7, {384, 96});
    add(world.root, world.minimap);
    add(world.root, world.group);
    add(world.group, world.control);
    add(world.control, world.panel);
    add(world.panel, world.picture);
    put(world.picture, widget::kPicture, kDuke);
    world.held = gun(kDukeGun, {kSlide, kLong});
  }
  void run(int ms = 200) { for (int i = 0; i < ms; i += 16) icon.tick(world.minimap, now += 16); }
  std::uintptr_t shape() const { return widgets::childNamed(world.panel, 0x57505601); }
  void takeRifle(std::vector<std::uint32_t> parts) {
    put(world.picture, widget::kPicture, kRifle);
    world.held = gun(kRifleGun, std::move(parts));
  }
  int pictureOpacity() const { return get<std::int8_t>(world.picture, widget::kOpacity); }
  bool shown() const { return shape() && widgets::isShown(shape()); }

  World world;
  std::uint64_t now = 100000;
  HudIcon icon{fns(), [] { return g->held; }, kBase, [](const std::string& s) { g->log.push_back(s); }};
};

}  // namespace

TEST_F(HudIconTest, DrawsTheFittedMuzzleOverThePicture) {
  run();
  ASSERT_TRUE(shown());
  EXPECT_EQ(widgets::childrenOf(world.panel), (std::vector{world.picture, shape()}));
  EXPECT_EQ(get<std::uint64_t>(shape(), widget::kFixedSize), get<std::uint64_t>(world.picture, widget::kSize));
  EXPECT_EQ(world.drawing, draw(partOf(kDuke, kLong), 0.75f));
  EXPECT_EQ(world.heap, 0);
  EXPECT_EQ(world.drawings, 1);
}

TEST_F(HudIconTest, AddsNothingWithoutAPartItKnows) {
  world.held = gun(kDukeGun, {kSlide});
  run();
  EXPECT_EQ(world.made, 0);
}

TEST_F(HudIconTest, DrawsAllFittedPartsTogether) {
  world.held = gun(kDukeGun, {kSight, kSlide, kLong, kFrame});
  run();
  const PartArt* parts[]{&partOf(kDuke, kFrame), &partOf(kDuke, kLong), &partOf(kDuke, kSight)};
  EXPECT_EQ(world.drawing, drawParts(parts, 0.75f));
  EXPECT_EQ(world.made, 1);
}

TEST_F(HudIconTest, SwapsThePictureForTheWholeGun) {
  put(world.picture, widget::kOpacity, std::int8_t{-1});
  takeRifle({kPistolBarrel, kFixedStock, kRail, kScope, kMagpull});
  run();
  ASSERT_TRUE(shown());
  const std::uint32_t fitted[]{kPistolBarrel, kFixedStock, kRail, kScope, kMagpull};
  const FittedArt a = fittedArt(*gunWithPicture(kRifle), fitted);
  EXPECT_TRUE(a.whole);
  EXPECT_EQ(world.drawing, drawParts(a.parts, 0.75f));
  EXPECT_EQ(pictureOpacity(), 0);
  EXPECT_EQ(get<std::int8_t>(shape(), widget::kOpacity), 100);
  EXPECT_EQ(world.drawings, 1);
  const int colours = world.colours;
  run();
  EXPECT_EQ(world.colours, colours);  // nothing more to do

  // Only parts that go on top: the game's picture again, with its own opacity.
  world.held = gun(kRifleGun, {kMagpull});
  run();
  EXPECT_EQ(pictureOpacity(), -1);
  EXPECT_TRUE(shown());
  EXPECT_EQ(world.drawing, draw(partOf(kRifle, kMagpull), 0.75f));
}

TEST_F(HudIconTest, PaintsAUniqueGun) {
  const GunArt& es9 = *std::ranges::find(art(), std::string("Girardi ES9"), [](const GunArt& x) { return std::string(x.name); });
  put(world.picture, widget::kPicture, es9.hudPicture);
  const std::vector<std::uint32_t> parts{0x6C02DA1F, 0x5987EB56, 0x505E4B62, 0x3C7FCAB1, 0x42B2465F,
                                         0xEE48726A, 0x798CF3EB, 0x2AE4A682, 0xD9E83DC4};
  world.held = gun(es9.weapon, parts);
  run();
  ASSERT_TRUE(shown());
  EXPECT_EQ(world.drawing, drawFitted(fittedArt(es9, parts), 0.75f));
  EXPECT_EQ(pictureOpacity(), 0);
  EXPECT_TRUE(std::ranges::any_of(world.log, [](const std::string& s) {
    return s.find("it is Quarter Mile ES9: its own paint") != std::string::npos;
  }));
}

TEST_F(HudIconTest, GivesThePictureBackAtOnce) {
  const auto start = [&] {
    takeRifle({kFixedStock});
    run();
    ASSERT_EQ(pictureOpacity(), 0);
  };
  start();
  put(world.picture, widget::kPicture, kOther);  // an unknown gun
  icon.tick(world.minimap, now += 1);
  EXPECT_EQ(pictureOpacity(), 100);
  EXPECT_FALSE(shown());
  start();
  put(world.picture, widget::kPicture, kDuke);  // a gun whose parts are not known yet
  icon.tick(world.minimap, now += 1);
  EXPECT_EQ(pictureOpacity(), 100);
  start();
  put(world.panel, widget::kChildCount, 1u);  // the drawing was taken out, and there is no room now
  world.canInsert = false;
  run();
  EXPECT_EQ(pictureOpacity(), 100);
}

TEST_F(HudIconTest, KeepsThePictureUntilTheDrawingIsPainted) {
  world.paints = false;
  takeRifle({kFixedStock});
  run(5000);
  EXPECT_EQ(pictureOpacity(), 100);
  EXPECT_NE(world.log.back().find("NOT painted"), std::string::npos);
}

TEST_F(HudIconTest, FollowsAnOpacityTheGameSetsMeanwhile) {
  takeRifle({kFixedStock});
  run();
  put(world.picture, widget::kOpacity, std::int8_t{40});
  run(40);
  EXPECT_EQ(pictureOpacity(), 0);
  EXPECT_EQ(get<std::int8_t>(shape(), widget::kOpacity), 40);
  world.held = gun(kRifleGun, {kMagpull});
  run();
  EXPECT_EQ(pictureOpacity(), 40);
}

TEST_F(HudIconTest, ChangesWithTheGun) {
  run();
  put(world.picture, widget::kPicture, kMediator);
  world.held = gun(0xABAAB924, {gunWithPicture(kMediator)->parts[0].part, kLong});
  icon.tick(world.minimap, now += 1);
  EXPECT_EQ(world.drawing.fills.empty(), false);
  EXPECT_EQ(world.drawing, draw(gunWithPicture(kMediator)->parts[0], 0.75f));
  // The picture may change before the gun in hand does: nothing until they agree.
  put(world.picture, widget::kPicture, kDuke);
  icon.tick(world.minimap, now += 1);
  EXPECT_FALSE(shown());
  world.held = gun(kDukeGun, {kLong});
  run();
  EXPECT_TRUE(shown());
  EXPECT_EQ(world.drawing, draw(partOf(kDuke, kLong), 0.75f));
  EXPECT_EQ(world.made, 1);
}

TEST_F(HudIconTest, AddsNothingForUnknownPicturesAndSaysSoOnce) {
  put(world.picture, widget::kPicture, kOther);
  run(1000);
  EXPECT_EQ(world.made, 0);
  ASSERT_EQ(world.log.size(), 2u);
  EXPECT_EQ(world.log[1], "no art for picture 1122334455667788, 62FDA717 in hand");
}

TEST_F(HudIconTest, HidesAtOnceWhenThePictureChanges) {
  run();
  put(world.picture, widget::kPicture, kOther);
  icon.tick(world.minimap, now += 1);
  EXPECT_FALSE(shown());
  put(world.picture, widget::kPicture, kDuke);
  run();
  EXPECT_TRUE(shown());
  EXPECT_EQ(world.made, 1);
}

TEST_F(HudIconTest, FollowsThePartThatIsFitted) {
  run();
  world.held = gun(kDukeGun, {kSlide, kShort});
  run();
  EXPECT_EQ(world.drawing, draw(partOf(kDuke, kShort), 0.75f));
  EXPECT_TRUE(shown());
  world.held = gun(kDukeGun, {kSlide});
  run();
  EXPECT_FALSE(shown());
  EXPECT_EQ(world.made, 1);
}

TEST_F(HudIconTest, KeepsThePartWhileTheGunIsPutAway) {
  run();
  for (const auto& h : {std::optional<HeldGun>{}, std::optional{gun(kDukeGun, {}, false)},
                        std::optional{gun(kDukeGun, {})}, std::optional{gun(0xA2719263, {}, false)}}) {
    world.held = h;
    run();
    EXPECT_TRUE(shown());
  }
}

TEST_F(HudIconTest, HidesWithThePictureAndRepaintsAfter) {
  run();
  put(world.picture, widget::kShown, std::uint8_t{0});
  run(16);
  EXPECT_FALSE(shown());
  const int before = world.repaints;
  put(world.picture, widget::kShown, std::uint8_t{1});
  run();
  EXPECT_TRUE(shown());
  EXPECT_GT(world.repaints, before);
}

TEST_F(HudIconTest, FadesWithThePicture) {
  run();
  put(world.picture, widget::kOpacity, std::int8_t{40});
  run(16);
  EXPECT_EQ(widgets::opacityOf(shape()), 40);
}

TEST_F(HudIconTest, FindsTheNewPictureAfterALoad) {
  run();
  put(world.picture, widget::kParent, std::uintptr_t{0});  // the old HUD is gone
  const auto panel = make(rva::kPanelVtable, 0x7EF48C91, {384, 96});
  world.control = make(rva::kPanelVtable, 0xF0EB7183, {416, 190});
  world.group = make(rva::kPanelVtable, 0x8EB61EEF, {416, 190});
  world.panel = panel;
  world.picture = make(rva::kImageVtable, 0xFDFA48E7, {384, 96});
  put(world.picture, widget::kPicture, kDuke);
  add(world.root, world.group);
  add(world.group, world.control);
  add(world.control, world.panel);
  add(world.panel, world.picture);
  run(3000);
  EXPECT_TRUE(shown());
  EXPECT_EQ(world.made, 2);
}

TEST_F(HudIconTest, GivesUpWhenNothingCanBeAdded) {
  world.canInsert = false;
  run(2000);
  EXPECT_EQ(world.made, 3);
  EXPECT_EQ(world.heap, 0);
}

TEST_F(HudIconTest, StaysAwayWhenThePictureHasAnotherShape) {
  put(world.picture, widget::kSize, std::array{164.f, 164.f});
  run();
  EXPECT_EQ(world.made, 0);
}

TEST_F(HudIconTest, SaysInTheLogWhatItDoes) {
  run(4000);
  ASSERT_EQ(world.log.size(), 4u);
  EXPECT_NE(world.log[1].find("68553697: drawing pi_suppressor_02"), std::string::npos);
  EXPECT_EQ(world.log[3].rfind("parts on screen", 0), 0u);
}

// Not a check: how long the work takes, on this computer.
TEST_F(HudIconTest, DISABLED_Timing) {
  using Clock = std::chrono::steady_clock;
  const auto us = [](Clock::duration d) { return std::chrono::duration<double, std::micro>(d).count(); };
  world.held = gun(kDukeGun, {kSight, kSlide, kLong, kFrame});
  run();
  constexpr int kFrames = 200000;
  auto t = Clock::now();
  for (int i = 0; i < kFrames; ++i) icon.tick(world.minimap, now += (i % 10 ? 0 : 100) / 6 + 1);
  std::printf("a frame with nothing new: %.2f us\n", us(Clock::now() - t) / kFrames);
  // Whole guns: a swapped part and up to four others.
  double worst = 0, sum = 0;
  std::size_t points = 0, bytes = 0, n = 0;
  for (const GunArt& a : art()) {
    std::vector<std::uint32_t> fitted;
    for (const Fit& f : a.fits)
      if (f.replaces && fitted.empty()) fitted.push_back(f.part);
    for (std::size_t i = 0; i < a.fits.size() && fitted.size() < 5; i += a.fits.size() / 4 + 1)
      fitted.push_back(a.fits[i].part);
    if (fitted.empty()) continue;
    t = Clock::now();
    const FittedArt f = fittedArt(a, fitted);
    const Drawing d = drawParts(f.parts, 0.75f);
    const double e = us(Clock::now() - t);
    std::size_t k = 0;
    for (const PartArt* p : f.parts) k += p->points.size() / 2;
    if (e > worst) worst = e, points = k, bytes = d.bytes.size();
    sum += e, ++n;
  }
  std::printf("a new drawing: %.0f us on average, worst %.0f us (%zu points, %zu bytes)\n", sum / n, worst, points, bytes);
  t = Clock::now();
  loadGunArt(artFile());
  std::printf("reading the art once: %.0f us\n", us(Clock::now() - t));
}
