#define _CRT_SECURE_NO_WARNINGS
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <vector>

#include "art.h"
#include "drawing_reader.h"

namespace {

constexpr std::uint64_t kDuke = 0x8539528545AF0273;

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
  EXPECT_EQ(parts, 715u);  // two of the 713 drawings serve two part numbers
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
        const auto carrier = std::ranges::find(g.parts, m.with, &PartArt::part);
        ASSERT_NE(carrier, g.parts.end()) << g.name << " " << p.name;
        const PartArt* two[]{&*carrier, &p};
        const auto alone = readDrawing(draw(p, 1)), both = readDrawing(drawParts(two, 1));
        if (carrier->order > p.order || !carrier->moves.empty()) continue;
        EXPECT_NEAR(both.back().commands[0].v[0] - alone.back().commands[0].v[0], m.dx / 8.0f, 0.01f)
            << g.name << " " << p.name;
        ++seen;
      }
  EXPECT_GT(seen, 20);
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
      EXPECT_FALSE(a.parts.empty()) << g.name << " " << f.name;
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

TEST_F(GunArtFile, RefusesDamagedFiles) {
  EXPECT_FALSE(loadGunArt({}));
  auto f = copyOfFile();
  EXPECT_FALSE(loadGunArt(std::span(f).first(f.size() / 2)));
  f[0] = std::byte{'X'};
  EXPECT_FALSE(loadGunArt(f));
  EXPECT_TRUE(allGunArt().empty());
  f = copyOfFile();
  f[48 + 16] = std::byte{0xFF}, f[48 + 18] = std::byte{0xFF};  // the first gun's first part
  EXPECT_FALSE(loadGunArt(f));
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
    const FittedArt a = fittedArt(*gunWithPicture(picture), numbers);
    const Drawing d = drawParts(a.parts, 1);
    out << "G " << std::hex << picture << std::dec << " " << a.whole << "\n";
    for (const ReadPath& p : readDrawing(d)) {
      out << (p.newLayer ? "L " : "R ") << d.fills.at(p.fill - 1);
      for (const ReadCommand& c : p.commands) out << " " << c.v[0] << " " << c.v[1];
      out << "\n";
    }
  }
}
