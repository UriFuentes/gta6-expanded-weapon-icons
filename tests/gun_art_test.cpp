#define _CRT_SECURE_NO_WARNINGS
#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <vector>

#include "art.h"
#include "drawing_reader.h"

namespace {

constexpr std::uint64_t kDuke = 0x8539528545AF0273;
constexpr std::uint32_t kAnyWrap = 0x36122A02;

float left(const std::vector<ReadPath>& paths) {
  float m = 1e9f;
  for (const ReadPath& r : paths)
    for (const ReadCommand& c : r.commands) m = std::min(m, c.v[0]);
  return m;
}
std::vector<std::byte> copyOfFile() {
  const auto f = artFile();
  return {f.begin(), f.end()};
}

class GunArtFile : public ::testing::Test {
 protected:
  void TearDown() override { ASSERT_TRUE(loadGunArt(artFile())); }
};

}  // namespace

TEST(GunArt, HasAllGunsAndAddOnParts) {
  std::size_t parts = 0;
  std::set<std::uint64_t> pictures;
  for (const GunArt& g : art()) {
    std::set<std::uint32_t> numbers;
    for (const PartArt& p : g.parts) numbers.insert(p.part);
    EXPECT_EQ(numbers.size(), g.parts.size()) << g.name;
    EXPECT_NE(g.weapon, 0u) << g.name;
    pictures.insert(g.hudPicture);
    parts += g.parts.size();
  }
  EXPECT_EQ(art().size(), 52u);
  EXPECT_EQ(pictures.size(), 52u);
  EXPECT_EQ(parts, 826u);  // as many as the two catalogs list as drawn and not replacing anything
}

TEST(GunArt, AgreesWithTheGameWhereThatWasSeen) {
  art();
  // From the probe: gun number and HUD picture seen together.
  EXPECT_EQ(gunWithPicture(kDuke)->weapon, 0x62FDA717u);
  EXPECT_EQ(gunWithPicture(0x7391AC4D9546628D)->weapon, 0xABAAB924u);
  EXPECT_EQ(gunWithPicture(0), nullptr);
}

TEST(GunArt, StaysNearThePictureAndIsNotTooHeavy) {
  for (const GunArt& g : art())
    for (const PartArt& p : g.parts) {
      EXPECT_FALSE(p.layers.empty()) << g.name << " " << p.name;
      EXPECT_LE(p.points.size(), 2 * 4000u) << g.name << " " << p.name;
      for (std::size_t i = 0; i < p.points.size(); i += 2) {
        ASSERT_GE(p.points[i], -8 * 250) << g.name << " " << p.name;
        ASSERT_LE(p.points[i], 8 * 650) << g.name << " " << p.name;
        ASSERT_GE(p.points[i + 1], -8 * 45) << g.name << " " << p.name;
        ASSERT_LE(p.points[i + 1], 8 * 230) << g.name << " " << p.name;
      }
    }
}

TEST(GunArt, NoLayerIsLostWithEverythingFitted) {
  for (const GunArt& g : art()) {
    std::vector<const PartArt*> all;
    std::size_t rings = 0;
    for (const PartArt& p : g.parts) all.push_back(&p), rings += p.rings.size();
    const Drawing d = drawParts(all, 1);
    EXPECT_LE(d.fills.size(), 62u) << g.name;
    EXPECT_EQ(readDrawing(d).size(), rings) << g.name;
  }
}

TEST(GunArt, DrawsAtTheSizeOfTheWidget) {
  art();
  const PartArt& p = partOf(kDuke, 0x68553697);
  const float full = left(readDrawing(draw(p, 1)));
  EXPECT_NEAR(full, 228.5f, 1.5f);  // as in 0.1.0
  EXPECT_NEAR(left(readDrawing(draw(p, 0.75f))), full * 0.75f, 0.01f);
}

TEST(GunArt, RimsLieUnderAllPartsAndSightsOverTheFrame) {
  art();
  const PartArt &frame = partOf(kDuke, 0x9BA8CBFE), &sight = partOf(kDuke, 0x79C256CF);
  ASSERT_EQ(frame.under, 1u);
  ASSERT_EQ(sight.under, 1u);
  ASSERT_LT(frame.order, sight.order);
  const PartArt *ab[]{&frame, &sight}, *ba[]{&sight, &frame};
  EXPECT_EQ(drawParts(ab, 1), drawParts(ba, 1));
  const auto both = readDrawing(drawParts(ab, 1)), f = readDrawing(draw(frame, 1)),
             s = readDrawing(draw(sight, 1));
  const std::size_t rf = frame.layers[0].rings, rs = sight.layers[0].rings;
  const auto start = [](const ReadPath& p) { return std::pair(p.commands[0].v[0], p.commands[0].v[1]); };
  EXPECT_EQ(start(both[0]), start(f[0]));
  EXPECT_EQ(start(both[rf]), start(s[0]));
  EXPECT_EQ(start(both[rf + rs]), start(f[rf]));
  EXPECT_EQ(start(both.back()), start(s.back()));
}

TEST(GunArt, PartsMoveWithWhatCarriesThem) {
  int seen = 0;
  for (const GunArt& g : art())
    for (const PartArt& p : g.parts)
      for (const PartMove& m : p.moves) {
        if (m.dx == PartMove::kRule) continue;
        const auto carrier = std::ranges::find(g.parts, m.with, &PartArt::part);
        if (carrier == g.parts.end()) {  // one that is not drawn on top: a barrel, say
          EXPECT_TRUE(std::ranges::find(g.fits, m.with, &Fit::part) != g.fits.end() ||
                      std::ranges::find(g.pieces, m.with, &PartArt::part) != g.pieces.end())
              << g.name << " " << p.name;
          continue;
        }
        const PartArt* two[]{&*carrier, &p};
        const auto alone = readDrawing(draw(p, 1)), both = readDrawing(drawParts(two, 1));
        if (carrier->order > p.order || !carrier->moves.empty()) continue;
        EXPECT_NEAR(both.back().commands[0].v[0] - alone.back().commands[0].v[0], m.dx / 8.0f, 0.01f)
            << g.name << " " << p.name;
        ++seen;
      }
  EXPECT_GT(seen, 20);
}

// The long barrel is the only one with a place for it.
TEST(GunArt, ShowsAPartThatNeedsAnotherOnlyWithThatOne) {
  const GunArt& hobo = *std::ranges::find_if(art(), [](const GunArt& g) { return std::string_view(g.name) == "Shrewsbury Hobo"; });
  constexpr std::uint32_t kChoke = 0xA360CDC3, kLongBarrel = 0x9ADAC390;
  const std::uint32_t alone[]{kChoke}, both[]{kChoke, kLongBarrel};
  EXPECT_TRUE(fittedArt(hobo, alone).parts.empty());
  const auto shown = fittedArt(hobo, both).parts;
  EXPECT_TRUE(std::ranges::any_of(shown, [](const PartArt* p) { return p->part == kChoke; }));
}

// The modular stock brings a grip along, which makes way for another one.
TEST(GunArt, HidesTheGripOfAStockBehindAnotherGrip) {
  art();
  const GunArt& mediator = *gunWithPicture(0x7391AC4D9546628D);
  constexpr std::uint32_t kStock = 0x4F6A9BD7, kGrip = 0x34D51C0C;
  const std::uint32_t stock[]{kStock}, both[]{kStock, kGrip};
  const auto count = [](const FittedArt& a, std::uint32_t part) {
    return std::ranges::count(a.parts, part, &PartArt::part);
  };
  const auto before = fittedArt(mediator, stock), after = fittedArt(mediator, both);
  EXPECT_EQ(count(after, kStock), count(before, kStock) - 1);
  EXPECT_EQ(count(before, kGrip), 0);
  EXPECT_GE(count(after, kGrip), 1);
}

TEST(GunArt, WholeGunsCoverEveryPartAndStayWithinLimits) {
  std::size_t swaps = 0, fits = 0, heaviest = 0;
  for (const GunArt& g : art()) {
    std::set<std::uint32_t> numbers;
    std::uint32_t plain = 0;
    ASSERT_EQ(g.pieces.size(), g.plain.size());
    for (std::size_t i = 0; i < g.pieces.size(); ++i) {
      EXPECT_FALSE(g.pieces[i].layers.empty()) << g.name << " " << g.pieces[i].name;
      if (g.plain[i] >= 0) plain |= 1u << g.plain[i];
      else numbers.insert(g.pieces[i].part);
    }
    EXPECT_NE(plain, 0u) << g.name;
    for (const Fit& f : g.fits) {
      EXPECT_TRUE(numbers.contains(f.as)) << g.name << " " << f.name;
      EXPECT_EQ(f.removes & ~plain, 0u) << g.name << " " << f.name;
      const std::uint32_t one[]{f.part};
      const FittedArt a = fittedArt(g, one);
      EXPECT_EQ(a.whole, f.replaces);
      const auto drawn = std::ranges::find(g.parts, f.part, &PartArt::part);
      const bool needsAnother = drawn != g.parts.end() &&
                                std::ranges::any_of(drawn->moves, [](const PartMove& m) {
                                  return m.dx == PartMove::kRule && m.dy != 0;
                                });
      EXPECT_EQ(a.parts.empty(), needsAnother) << g.name << " " << f.name;
      std::size_t points = 0;
      for (const PartArt* p : a.parts) points += p->points.size() / 2;
      heaviest = std::max(heaviest, points);
      swaps += f.replaces, ++fits;
    }
    std::vector<const PartArt*> all;
    std::size_t rings = 0;
    for (const PartArt& p : g.pieces) all.push_back(&p), rings += p.rings.size();
    const Drawing d = drawParts(all, 1);
    EXPECT_LE(d.fills.size(), 62u) << g.name;
    EXPECT_EQ(readDrawing(d).size(), rings) << g.name;
  }
  EXPECT_GE(swaps, 339u);
  EXPECT_GE(fits, 715u + 339u);
  EXPECT_LT(heaviest, 40000u);
  std::printf("heaviest gun with one part: %zu points\n", heaviest);
}

TEST(GunArt, SwappedPartsLeaveNothingOfTheOldOnes) {
  art();
  const GunArt& g = *gunWithPicture(0x25224C982D7DCC10);
  const std::uint32_t fitted[]{0x0D9EE64F, 0x0ACBC3F4, 0x390B62C5, 0xC46E2FAE};
  const FittedArt a = fittedArt(g, fitted);
  ASSERT_TRUE(a.whole);
  std::set<std::string> names;
  for (const PartArt* p : a.parts) names.insert(p->name);
  for (const char* gone : {"ar_duke_01_barrel_01", "ar_duke_01_stock_01", "ar_duke_01_handguard_01",
                           "ar_duke_01_handle_01", "ar_duke_01_fsights_01"})
    EXPECT_FALSE(names.contains(gone)) << gone;
  for (const char* on : {"ar_duke_01_barrel_04", "ar_duke_01_stock_03", "ar_duke_01_frontrail_04",
                         "optic_scope_01", "ar_duke_01_receiver_01", "ar_mag_01a"})
    EXPECT_TRUE(names.contains(on)) << on;
}

TEST(GunArt, KnowsEveryUniqueGunByTheParts) {
  art();
  ASSERT_EQ(allPaintedGuns().size(), 118u);
  std::set<std::string> names;
  for (const PaintedGun& u : allPaintedGuns()) {
    names.insert(u.art.name);
    int guns = 0;
    for (const GunArt& g : art()) {
      if (g.weapon != u.gun->weapon) continue;
      ++guns;
      const FittedArt a = fittedArt(g, u.kit);
      EXPECT_EQ(a.unique, &u) << u.art.name;
      EXPECT_TRUE(a.whole && a.painted) << u.art.name;
      ASSERT_EQ(a.parts.size(), 1u) << u.art.name;
      const Drawing d = drawFitted(a, 1);
      EXPECT_LE(d.fills.size(), 62u) << u.art.name;
      EXPECT_EQ(readDrawing(d).size(), u.art.rings.size()) << u.art.name;
    }
    EXPECT_GT(guns, 0) << u.art.name;
    EXPECT_LE(u.art.points.size(), 2 * 15000u) << u.art.name;
  }
  EXPECT_EQ(names.size(), 118u);
}

TEST(GunArt, KnowsThePartsOfEverySet) {
  art();
  ASSERT_EQ(allKits().size(), 127u);
  const std::vector<std::uint32_t> gorse{0xF379B22A, 0x2E8203DF, 0x07CA98B8, 0x5CB1DA92, 0xF91500EB, 0xDC6F5E9A,
                                         0xD3A5B7C4, 0x56A8BBCB, 0x8AA88651, 0xFC8E4DAF, 0x7E6C9BA8};  // from a log
  const std::uint32_t set[]{0x1EAC0CE3}, mixed[]{0x12345678, 0x1EAC0CE3, 0x07CA98B8};
  EXPECT_TRUE(std::ranges::is_permutation(withoutKits(set), gorse));
  EXPECT_EQ(withoutKits(mixed).size(), gorse.size() + 1);  // nothing twice, and other parts stay
  EXPECT_EQ(withoutKits(gorse), gorse);
  // Every unique gun is found from the number of a set.
  std::set<const PaintedGun*> found;
  for (const Kit& k : allKits()) {
    const std::uint32_t one[]{k.number};
    for (const GunArt& g : art())
      if (const auto a = fittedArt(g, withoutKits(one)); a.painted) found.insert(a.unique);
  }
  EXPECT_EQ(found.size(), allPaintedGuns().size());
}

TEST(GunArt, NormalGunsAreNotTakenForUniqueOnes) {
  for (const GunArt& g : art()) {
    EXPECT_EQ(fittedArt(g, {}).unique, nullptr);
    std::vector<std::uint32_t> all;
    for (const Fit& f : g.fits) all.push_back(f.part);
    EXPECT_EQ(fittedArt(g, all).unique, nullptr) << g.name;
  }
}

namespace {
const std::vector<std::uint32_t> kQuarterMile{0x6C02DA1F, 0x5987EB56, 0x505E4B62, 0x3C7FCAB1, 0x42B2465F,
                                              0xEE48726A, 0x798CF3EB, 0x2AE4A682, 0xD9E83DC4};  // from a log
const GunArt& es9() {
  return *std::ranges::find(art(), std::string("Girardi ES9"), [](const GunArt& g) { return std::string(g.name); });
}
}  // namespace

TEST(GunArt, AUniqueGunShowsWhatIsDoneToIt) {
  const GunArt& g = es9();
  auto parts = kQuarterMile;
  const FittedArt asFound = fittedArt(g, parts);
  ASSERT_TRUE(asFound.painted);
  EXPECT_STREQ(asFound.unique->art.name, "Quarter Mile ES9");

  // A part added: on top of the paint.
  const auto kit = asFound.unique->kit;
  const auto added = std::ranges::find_if(g.parts, [&](const PartArt& p) {
    return std::string(p.name).starts_with("pi_flashlight") && std::ranges::find(kit, p.part) == kit.end();
  });
  ASSERT_NE(added, g.parts.end());
  parts.push_back(added->part);
  const FittedArt more = fittedArt(g, parts);
  EXPECT_TRUE(more.painted);
  EXPECT_EQ(more.parts, (std::vector{&asFound.unique->art, &*added}));
  EXPECT_LE(drawFitted(more, 1).fills.size(), 62u);

  // Its suppressor taken off: the normal drawing, which shows the gun as it is.
  auto less = kQuarterMile;
  const auto seen = std::ranges::find_if(less, [&](std::uint32_t n) {
    return std::ranges::find(g.fits, n, &Fit::part) != g.fits.end();
  });
  ASSERT_NE(seen, less.end());
  less.erase(seen);
  EXPECT_FALSE(fittedArt(g, less).painted);
  EXPECT_NE(fittedArt(g, less).unique, nullptr);

  // Wrapped in something else.
  auto wrapped = kQuarterMile;
  wrapped.push_back(asFound.unique->cover[0]);
  EXPECT_FALSE(fittedArt(g, wrapped).painted);
  // Without its number it is an ordinary gun.
  auto plain = kQuarterMile;
  plain.erase(plain.begin());
  EXPECT_EQ(fittedArt(g, plain).unique, nullptr);
}

TEST(GunArt, NothingIsLostFromAUniqueGunWithPartsAdded) {
  art();
  std::size_t tried = 0;
  for (const PaintedGun& u : allPaintedGuns())
    for (const GunArt& g : art()) {
      if (g.weapon != u.gun->weapon) continue;
      for (const PartArt& p : u.gun->parts) {
        std::vector<std::uint32_t> with(u.kit.begin(), u.kit.end());
        with.push_back(p.part);
        const FittedArt a = fittedArt(g, with);
        if (!a.painted || a.parts.size() < 2) continue;
        const Drawing d = drawFitted(a, 1);
        ASSERT_LE(d.fills.size(), 62u);
        EXPECT_EQ(readDrawing(d).size(), u.art.rings.size() + p.rings.size()) << u.art.name << " " << p.name;
        ++tried;
      }
    }
  EXPECT_GT(tried, 500u);
}

std::vector<char> otherFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
std::vector<Drawing> everyPartAlone() {
  std::vector<Drawing> o;
  for (const GunArt& g : allGunArt())
    for (const Fit& f : g.fits) o.push_back(drawFitted(fittedArt(g, std::span(&f.part, 1)), 1));
  return o;
}

TEST_F(GunArtFile, NoUniqueDiffersOnlyInTheUniqueGuns) {
  art();
  const auto mine = everyPartAlone();
  // What the shop sells looks the same on both.
  const auto inPaint = [] {
    std::vector<Drawing> o;
    std::size_t i = 0;
    for (const GunArt& g : allGunArt())
      for (int n = 0; n < 7; ++n) {
        const std::uint32_t two[]{allPaints()[(i += 31) % allPaints().size()].number, allWraps()[i % allWraps().size()].number};
        o.push_back(drawFitted(fittedArt(g, std::span(two, n % 2 + 1)), 1));
      }
    return o;
  };
  const auto paint = inPaint();
  std::vector<std::pair<std::uint64_t, std::vector<std::uint32_t>>> unique;
  for (const PaintedGun& u : allPaintedGuns()) {
    unique.emplace_back(u.gun->hudPicture, std::vector<std::uint32_t>(u.kit.begin(), u.kit.end()));
    for (std::uint32_t n : u.key)
      if (std::ranges::find(u.kit, n) == u.kit.end()) unique.back().second.push_back(n);
  }
  const auto raw = otherFile(WP_NO_UNIQUE_ART);
  ASSERT_TRUE(loadGunArt(std::as_bytes(std::span(raw))));
  EXPECT_TRUE(allPaintedGuns().empty());
  EXPECT_EQ(allKits().size(), 127u);  // their parts show in this one too
  EXPECT_EQ(allPaints().size(), 483u);
  EXPECT_EQ(allWraps().size(), 129u);
  EXPECT_TRUE(mine == everyPartAlone());
  EXPECT_TRUE(paint == inPaint());
  // Some came with ordinary paints of the shop: those do not show, but paint that is added does.
  ASSERT_EQ(unique.size(), 118u);
  std::size_t taken = 0;
  for (auto& [picture, numbers] : unique) {
    const GunArt& g = *gunWithPicture(picture);
    const FittedArt a = fittedArt(g, numbers);
    EXPECT_EQ(a.unique, nullptr);
    EXPECT_EQ(a.paint, GunPaint{}) << g.name;
    EXPECT_EQ(a.wrap.wrap, nullptr) << g.name;
    numbers.push_back(kAnyWrap);
    taken += fittedArt(g, numbers).wrap.wrap != nullptr;
  }
  EXPECT_GT(taken, 80u);
  const GunArt& g = es9();
  const FittedArt a = fittedArt(g, kQuarterMile);
  EXPECT_EQ(a.unique, nullptr);
  EXPECT_FALSE(a.parts.empty());  // its suppressor on the game's picture, as in 0.3.0
}

TEST_F(GunArtFile, NoColorsDiffersOnlyInTheShopsPaint) {
  art();
  const auto mine = everyPartAlone();
  const auto uniqueGuns = [] {
    std::vector<Drawing> o;
    for (const PaintedGun& u : allPaintedGuns()) {
      std::vector<std::uint32_t> n(u.kit.begin(), u.kit.end());
      n.insert(n.end(), u.key.begin(), u.key.end());
      const FittedArt a = fittedArt(*u.gun, n);
      EXPECT_TRUE(a.painted) << u.art.name;
      o.push_back(drawFitted(a, 1)), o.push_back(drawOnWheel(*u.gun, a, 1));
    }
    return o;
  };
  const auto unique = uniqueGuns();
  std::vector<std::uint32_t> sold;
  for (const Paint& p : allPaints()) sold.push_back(p.number);
  const auto raw = otherFile(WP_NO_COLORS_ART);
  ASSERT_TRUE(loadGunArt(std::as_bytes(std::span(raw))));
  EXPECT_EQ(allPaintedGuns().size(), 118u);
  EXPECT_TRUE(allPaints().empty());
  EXPECT_TRUE(allWraps().empty());
  EXPECT_TRUE(mine == everyPartAlone());
  EXPECT_TRUE(unique == uniqueGuns());
  for (const GunArt& g : allGunArt()) EXPECT_EQ(fittedArt(g, sold), fittedArt(g, {})) << g.name;
}

TEST_F(GunArtFile, RefusesDamagedFiles) {
  EXPECT_FALSE(loadGunArt({}));
  auto f = copyOfFile();
  EXPECT_FALSE(loadGunArt(std::span(f).first(f.size() / 2)));
  f[0] = std::byte{'X'};
  EXPECT_FALSE(loadGunArt(f));
  EXPECT_TRUE(allGunArt().empty());
  f = copyOfFile();
  f[64 + 28] = std::byte{0xFF}, f[64 + 30] = std::byte{0xFF};  // the first gun's first part
  EXPECT_FALSE(loadGunArt(f));
}

TEST(GunArt, KnowsThePictureOnTheWheel) {
  std::set<std::uint64_t> pictures;
  std::set<std::uint32_t> items;
  for (const GunArt& g : art()) {
    pictures.insert(g.wheel.picture);
    items.insert(g.item);
    EXPECT_EQ(gunWithWheelPicture(g.wheel.picture), &g) << g.name;
    EXPECT_TRUE(g.wheel.width == 256 || g.wheel.width == 512) << g.name;
    EXPECT_NEAR(g.wheel.scale, 1.05f, 0.06f) << g.name;
  }
  EXPECT_EQ(pictures.size(), 52u);
  EXPECT_EQ(items.size(), 52u);
  EXPECT_EQ(gunWithWheelPicture(kDuke), nullptr);
}

TEST(GunArt, IsTheOtherWayRoundOnTheWheel) {
  art();
  const GunArt& g = *gunWithPicture(kDuke);
  FittedArt a;
  a.parts = {&partOf(kDuke, 0x68553697)};
  const auto hud = readDrawing(drawFitted(a, 1)), on = readDrawing(drawOnWheel(g, a, 0.64f));
  ASSERT_EQ(hud.size(), on.size());
  for (std::size_t i = 0; i < hud.size(); ++i) {
    ASSERT_EQ(hud[i].commands.size(), on[i].commands.size());
    // Backwards; the last command only closes the outline.
    for (std::size_t k = 0; k + 1 < hud[i].commands.size(); ++k) {
      const auto &h = hud[i].commands[k].v, &w = on[i].commands[on[i].commands.size() - 2 - k].v;
      ASSERT_NEAR(w[0], 0.64f * (g.wheel.scale * (512 - h[0]) + g.wheel.x0), 0.1f);
      ASSERT_NEAR(w[1], 0.64f * (g.wheel.scale * h[1] + g.wheel.y0), 0.1f);
    }
  }
}

TEST(GunArt, LetteringOfUniqueGunsIsTheirOwnOnTheWheel) {
  art();
  int other = 0;
  for (const PaintedGun& u : allPaintedGuns()) {
    EXPECT_FALSE(u.wheelArt.layers.empty()) << u.art.name;
    other += u.wheelArt.points.data() != u.art.points.data();
    std::vector<std::uint32_t> fitted(u.key.begin(), u.key.end());
    fitted.insert(fitted.end(), u.kit.begin(), u.kit.end());
    const FittedArt a = fittedArt(*u.gun, fitted);
    if (!a.painted || a.parts.size() != 1) continue;
    FittedArt flat;
    flat.parts = {&u.wheelArt};
    EXPECT_EQ(drawOnWheel(*u.gun, a, 1), drawOnWheel(*u.gun, flat, 1)) << u.art.name;
  }
  EXPECT_EQ(other, 16);
}

// Not a check: writes the drawings of the part lists in WP_DUMP_IN (a line: picture part part ..., hex)
// to WP_DUMP_OUT, for tools/art/pack/combos.py to make pictures of.
TEST(GunArt, DISABLED_Dump) {
  art();
  std::ifstream in(std::getenv("WP_DUMP_IN"));
  std::ofstream out(std::getenv("WP_DUMP_OUT"));
  ASSERT_TRUE(in && out);
  for (std::string line; std::getline(in, line);) {
    std::istringstream s(line);
    std::uint64_t picture;
    s >> std::hex >> picture;
    std::vector<std::uint32_t> numbers;
    for (std::uint32_t n; s >> n;) numbers.push_back(n);
    const GunArt& gun = *gunWithPicture(picture);
    const FittedArt a = fittedArt(gun, numbers);
    const Drawing d = std::getenv("WP_DUMP_WHEEL") ? drawOnWheel(gun, a, 1) : drawFitted(a, 1);
    out << "G " << std::hex << picture << std::dec << " " << a.whole << "\n";
    for (const ReadPath& p : readDrawing(d)) {
      out << (p.newLayer ? "L " : "R ") << d.fills.at(p.fill - 1);
      for (const ReadCommand& c : p.commands) out << " " << c.v[0] << " " << c.v[1];
      out << "\n";
    }
  }
}

// The Mediator with a Duke 556 stock, parts as in a log of 2027-01-01. Since 0.5.1 the art has the grip in
// the stock's drawing, so the one from the Duke 556 is not added to it.
TEST(GunArtFixes, TheMediatorGetsNoSecondPistolGripWithTheDukeStocks) {
  const auto& mediator = *std::ranges::find(art(), 0xE685E32Fu, &GunArt::item);
  const auto added = [&](std::vector<std::uint32_t> parts) {
    const FittedArt a = fittedArt(mediator, parts);
    return std::ranges::count_if(a.parts, [](const PartArt* p) { return std::string(p->name) == "ar_duke_01_pgrip_01"; });
  };
  EXPECT_EQ(added({0x4F6A9BD7, 0xA6C09D9E, 0x02D02F85, 0xD4E0CEAB, 0x663CE452}), 0);
  EXPECT_EQ(added({0x7C9FF641}), 0);
}

TEST(GunArtFixes, TheOrderOfThePartsDoesNotMatter) {
  for (const GunArt& g : art()) {
    std::vector<std::uint32_t> parts;
    for (const Fit& f : g.fits) parts.push_back(f.part);
    const FittedArt one = fittedArt(g, parts);
    std::ranges::reverse(parts);
    EXPECT_EQ(one, fittedArt(g, parts)) << g.name;
  }
}

// Every part on its own, everything together, and every unique gun: in the middle of the box, clear of
// its edges, of the ammunition and of the badges.
TEST(GunArtFixes, EveryGunFitsInItsBoxOnTheWheel) {
  float smallest = 1;
  const auto check = [&](const GunArt& g, const std::vector<std::uint32_t>& parts, const char* what) {
    const FittedArt a = wholeArt(g, fittedArt(g, parts));
    if (a.parts.empty()) return;
    const float w = g.wheel.width * 0.64f, h = 256 * 0.64f;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    bool badges = false;
    for (const ReadPath& p : readDrawing(drawInBox(g, a, w, h)))
      for (const ReadCommand& c : p.commands) {
        const float x = c.v[0] - w / 2, y = c.v[1] - h / 2;
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        badges |= x > 68.1f && y < -34.1f;
      }
    EXPECT_NEAR(x0 + x1, 0, 0.2f) << g.name << " " << what;
    EXPECT_NEAR(y0 + y1, 0, 0.2f) << g.name << " " << what;
    EXPECT_LE(x1, 176.1f) << g.name << " " << what;
    EXPECT_LE(y1, 74.1f) << g.name << " " << what;
    EXPECT_FALSE(badges) << g.name << " " << what;
    float u0 = 1e9f, u1 = -1e9f;
    for (const ReadPath& p : readDrawing(drawOnWheel(g, a, 0.64f)))
      for (const ReadCommand& c : p.commands) u0 = std::min(u0, c.v[0]), u1 = std::max(u1, c.v[0]);
    const float s = (x1 - x0) / (u1 - u0);
    EXPECT_LE(s, 1.01f) << g.name;
    if (std::getenv("WP_SIZES") && s < 0.75f) std::printf("%.2f %s %s\n", s, g.name, what);
    smallest = std::min(smallest, s);
  };
  for (const GunArt& g : art()) {
    std::vector<std::uint32_t> all;
    for (const Fit& f : g.fits) {
      check(g, {f.part}, f.name);
      all.push_back(f.part);
      check(g, all, "many");
    }
  }
  for (const PaintedGun& u : allPaintedGuns()) {
    std::vector<std::uint32_t> fitted(u.key.begin(), u.key.end());
    fitted.insert(fitted.end(), u.kit.begin(), u.kit.end());
    check(*u.gun, fitted, u.art.name);
  }
  std::printf("smallest: %.2f of the game's size\n", smallest);
}

namespace {

constexpr std::uint32_t kExtraDark = 0x1C187B1F, kPolymerDirt = 0xEF4E1945, kSmallDirt = 0x15964FAB,
                        kSmallCoatrez = 0xEDA7DF36, kWrap = 0x36122A02;

bool uses(const Drawing& d, std::uint32_t argb) { return std::ranges::find(d.fills, argb) != d.fills.end(); }

// The paint of the shop with that name for an area.
std::uint32_t paintFor(std::uint32_t area, std::string_view name) {
  for (const Paint& p : allPaints())
    if ((p.area & ~Paint::kFinish) == area && name == p.name) return p.number;
  throw std::runtime_error("no such paint");
}

}  // namespace

TEST(GunPaint, IsWhatTheShopSells) {
  art();
  EXPECT_EQ(allPaints().size(), 483u);
  EXPECT_EQ(std::ranges::count(allPaints(), Paint::kWrap, &Paint::area), 129);
  const auto dirt = std::ranges::find(allPaints(), kPolymerDirt, &Paint::number);
  ASSERT_NE(dirt, allPaints().end());
  EXPECT_STREQ(dirt->name, "Dirt");
  EXPECT_EQ(dirt->rgb, 0x605746u);
  EXPECT_EQ(dirt->area, 5u);
  EXPECT_EQ(std::ranges::count_if(allPaints(), [](const Paint& p) { return p.area != Paint::kWrap && p.rgb; }), 354);
  // Metal shows darker in the game than its raw colour, C9C9C7 here.
  const auto aluminum = std::ranges::find(allPaints(), paintFor(0, "Aluminum"), &Paint::number);
  EXPECT_EQ(aluminum->rgb, 0x848482u);
  for (const Paint& p : allPaints()) {
    if (p.area != Paint::kWrap) EXPECT_EQ(painted(p.rgb, 64), 0xFF000000 | p.rgb) << p.name;
  }
}

TEST(GunPaint, NeedsTheWholeGunAndHasTheColourOfTheGame) {
  art();
  const GunArt& duke = *gunWithPicture(kDuke);
  const std::uint32_t dark[]{kExtraDark}, both[]{kExtraDark, 0x68553697};
  const FittedArt a = fittedArt(duke, dark);
  EXPECT_TRUE(a.whole && !a.painted);
  EXPECT_EQ(a.paint, (GunPaint{0, 0, 0, 0, 0, 0, 0xFF222022}));
  EXPECT_TRUE(uses(drawFitted(a, 1), 0xFF222022));
  EXPECT_TRUE(uses(drawOnWheel(duke, a, 1), 0xFF222022));
  EXPECT_TRUE(uses(drawInBox(duke, a, 300, 164), 0xFF222022));
  const FittedArt b = fittedArt(duke, both);
  EXPECT_TRUE(b.whole);
  EXPECT_EQ(b.parts.size(), a.parts.size() + 1);
  EXPECT_NE(a, fittedArt(duke, {}));
  // Paint for an area that the gun does not have changes nothing.
  const std::uint32_t none[]{paintFor(4, "Panther")};
  EXPECT_EQ(fittedArt(duke, none), fittedArt(duke, {}));
}

TEST(GunPaint, ColourGoesOverTheFinish) {
  art();
  const GunArt& duke = *gunWithPicture(kDuke);
  const std::uint32_t one[]{kSmallDirt, kSmallCoatrez}, other[]{kSmallCoatrez, kSmallDirt}, finish[]{kSmallCoatrez};
  EXPECT_EQ(fittedArt(duke, one).paint[2], 0xFF625944);
  EXPECT_EQ(fittedArt(duke, one), fittedArt(duke, other));
  EXPECT_EQ(fittedArt(duke, finish).paint[2], 0xFF373E4F);
}

TEST(GunPaint, AWrapGoesOverThePaint) {
  art();
  const GunArt& duke = *gunWithPicture(kDuke);
  const std::uint32_t with[]{kExtraDark, kWrap}, without[]{kExtraDark}, only[]{kWrap};
  const FittedArt a = fittedArt(duke, with), b = fittedArt(duke, without), c = fittedArt(duke, only);
  ASSERT_NE(a.wrap.wrap, nullptr);
  EXPECT_EQ(a.wrap.wrap->number, kWrap);
  EXPECT_FLOAT_EQ(a.wrap.tile, duke.tile / a.wrap.wrap->per);
  EXPECT_TRUE(a.whole && !a.painted);
  EXPECT_EQ(a.paint, b.paint);
  EXPECT_EQ(a.parts, b.parts);
  EXPECT_NE(a, b);
  EXPECT_TRUE(c.whole);
  EXPECT_EQ(c.paint, GunPaint{});
  const std::uint32_t base = a.wrap.wrap->layers[0].argb;
  EXPECT_TRUE(uses(drawFitted(a, 1), base));
  EXPECT_TRUE(uses(drawOnWheel(duke, a, 1), base));
  EXPECT_TRUE(uses(drawInBox(duke, a, 300, 164), base));
  EXPECT_FALSE(uses(drawFitted(b, 1), base));
}

// The guns of which no standard part takes a wrap in the game, and every wrap once on a gun.
TEST(GunPaint, EveryWrapOnEveryGunThatTakesOne) {
  art();
  ASSERT_EQ(allWraps().size(), 129u);
  std::size_t without = 0, i = 0, most = 0;
  for (const GunArt& g : art()) {
    bool any = false;
    for (int n = 0; n < 5; ++n, ++i) {
      const Wrap& w = allWraps()[i % allWraps().size()];
      const FittedArt a = fittedArt(g, std::span(&w.number, 1));
      if (!a.wrap.wrap) continue;
      any = true;
      const Drawing d = drawFitted(a, 1);
      most = std::max(most, d.bytes.size());
      EXPECT_LE(d.fills.size(), 62u) << g.name << " " << w.name;
      // Nothing of it lies beyond the gun as it is without.
      const auto box = [](const Drawing& q) {
        std::array<float, 4> b{1e9f, 1e9f, -1e9f, -1e9f};
        for (const ReadPath& r : readDrawing(q))
          for (const ReadCommand& c : r.commands)
            b = {std::min(b[0], c.v[0]), std::min(b[1], c.v[1]), std::max(b[2], c.v[0]), std::max(b[3], c.v[1])};
        return b;
      };
      const auto with = box(d), plain = box(drawFitted(wholeArt(g, [&] { FittedArt q = a; q.wrap = {}; return q; }()), 1));
      for (int k = 0; k < 4; ++k) EXPECT_NEAR(with[k], plain[k], 0.6f) << g.name << " " << w.name;
    }
    without += !any;
  }
  EXPECT_EQ(without, 9u);
  EXPECT_LT(most, 2'000'000u);
  RecordProperty("most", static_cast<int>(most));
}

// How heavy the drawings are, next to those of the unique guns.
TEST(GunPaint, DISABLED_WrapCost) {
  art();
  const auto look = [](const char* what, const std::vector<std::pair<const GunArt*, FittedArt>>& all) {
    std::size_t bytes = 0, most = 0;
    double ms = 0, slowest = 0;
    for (const auto& [g, a] : all) {
      const auto from = std::chrono::steady_clock::now();
      const Drawing d = drawFitted(a, 1);
      const double t = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
      bytes += d.bytes.size(), most = std::max(most, d.bytes.size()), ms += t, slowest = std::max(slowest, t);
    }
    std::printf("%s: %zu, mean %zu KB %.2f ms, most %zu KB %.2f ms\n", what, all.size(), bytes / all.size() / 1024,
                ms / all.size(), most / 1024, slowest);
  };
  std::vector<std::pair<const GunArt*, FittedArt>> unique, plain, wrapped;
  for (const PaintedGun& u : allPaintedGuns()) unique.emplace_back(u.gun, fittedArt(*u.gun, u.kit));
  for (const GunArt& g : art())
    for (const Wrap& w : allWraps()) {
      FittedArt a = fittedArt(g, std::span(&w.number, 1));
      if (!a.wrap.wrap) break;
      wrapped.emplace_back(&g, a);
      if (&w == &allWraps()[0]) a.wrap = {}, plain.emplace_back(&g, a);
    }
  look("unique", unique), look("whole", plain), look("wrapped", wrapped);
}

// Wooden and polymer versions of a part take the paint of what they are made of.
TEST(GunPaint, WoodAndPolymerPartsTakeTheirOwn) {
  art();
  const auto hunter = std::ranges::find(art(), std::string_view("Shrewsbury SM-69"), &GunArt::name);
  ASSERT_NE(hunter, art().end());
  const std::uint32_t wood = paintFor(6, "Dark"), polymer = paintFor(4, "Panther"), stock = 0x01743993;
  const std::uint32_t plain[]{wood, polymer}, wooden[]{stock, wood, polymer};
  EXPECT_EQ(fittedArt(*hunter, plain).paint, (GunPaint{0, 0, 0, 0, 0xFF1F1F1F, 0, 0}));
  EXPECT_EQ(fittedArt(*hunter, wooden).paint, (GunPaint{0, 0, 0, 0, 0, 0, 0xFF673417}));
}

// Every gun, each area alone and all of them at once in different paints: the exact colours are
// there, and not too many.
TEST(GunPaint, EveryAreaOfEveryGunShowsItsColour) {
  art();
  const std::uint32_t colours[]{paintFor(0, "Gold Plating"), paintFor(1, "Cobalt"),  paintFor(2, "Chrome Plating"),
                                paintFor(3, "Brick"),        paintFor(4, "Raspberry"), paintFor(5, "Dirt"),
                                paintFor(6, "Red")};
  std::size_t areas = 0;
  for (const GunArt& g : art()) {
    const auto check = [&](std::span<const std::uint32_t> fitted) {
      const FittedArt a = fittedArt(g, fitted);
      const Drawing d = drawFitted(a, 1);
      EXPECT_LE(d.fills.size(), 62u) << g.name;
      for (std::uint32_t c : a.paint)
        if (c) {
          ++areas;
          EXPECT_TRUE(uses(d, c)) << g.name << " " << std::hex << c;
        }
      return a.paint != GunPaint{};
    };
    for (const std::uint32_t& c : colours) check({&c, 1});
    EXPECT_TRUE(check(colours)) << g.name;
    // With each part too: some areas are only on those.
    for (const Fit& f : g.fits) {
      std::vector<std::uint32_t> all(std::begin(colours), std::end(colours));
      all.push_back(f.part);
      check(all);
    }
  }
  EXPECT_GT(areas, 52u * 4);
}
