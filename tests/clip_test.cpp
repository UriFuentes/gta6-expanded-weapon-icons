#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <map>
#include <random>

#include "art.h"
#include "core/clip.h"

namespace {

using clip::Point;
using clip::Ring;
using clip::Shape;

Ring star(std::mt19937& rng, Point middle, double least, double most, int corners, bool turned) {
  std::uniform_real_distribution<double> far(least, most);
  Ring r;
  for (int i = 0; i < corners; ++i) {
    const double a = 2 * std::numbers::pi * (turned ? corners - i : i) / corners, d = far(rng);
    r.push_back({middle.x + d * std::cos(a), middle.y + d * std::sin(a)});
  }
  return r;
}
int turns(const Shape& s, Point p) {  // how often the outlines go round it
  int n = 0;
  for (const Ring& r : s)
    for (std::size_t i = 0; i < r.size(); ++i) {
      const Point a = r[i], b = r[(i + 1) % r.size()];
      if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) n += b.y > a.y ? 1 : -1;
    }
  return n;
}
double area(const Shape& s) {
  double a = 0;
  for (const Ring& r : s)
    for (std::size_t i = 0; i < r.size(); ++i) {
      const Point p = r[i], q = r[(i + 1) % r.size()];
      a += (p.x * q.y - q.x * p.y) / 2;
    }
  return a;
}

}  // namespace

TEST(Clip, KeepsExactlyWhatIsInBoth) {
  std::mt19937 rng(7);
  std::uniform_real_distribution<double> place(-60, 60);
  for (int round = 0; round < 300; ++round) {
    const bool turnA = round & 1, turnB = round & 2;
    Shape a{star(rng, {0, 0}, 50, 100, 3 + round % 40, turnA), star(rng, {0, 0}, 5, 24, 9, !turnA)},
        b{star(rng, {0, 0}, 50, 100, 5 + round % 31, turnB), star(rng, {0, 0}, 5, 24, 7, !turnB)};
    // With few corners the outline comes closer than the hole's: leave the hole out.
    if (a[0].size() < 8) a.pop_back();
    const Point by{place(rng), place(rng)};
    Shape out;
    clip::Region(a).cut(b, by.x, by.y, out);
    int wrong = 0;
    for (int i = 0; i < 2000; ++i) {
      const Point p{place(rng) * 1.7, place(rng) * 1.7};
      const bool both = turns(a, p) && turns(b, {p.x - by.x, p.y - by.y});
      wrong += std::abs(turns(out, p)) != (both ? 1 : 0);
    }
    EXPECT_LE(wrong, 2) << round;  // bits too small to draw are left out
    if (!out.empty()) EXPECT_EQ(area(out) > 0, area(a) > 0) << round;
  }
}

TEST(Clip, WholeOutlinesInsideEachOther) {
  std::mt19937 rng(1);
  const Shape big{star(rng, {0, 0}, 90, 100, 30, false)}, small{star(rng, {0, 0}, 10, 20, 12, true)};
  Shape out;
  clip::Region(big).cut(small, 3, 4, out);
  ASSERT_EQ(out.size(), 1u);
  EXPECT_NEAR(area(out), std::abs(area(small)), 1e-6);
  out.clear();
  clip::Region(small).cut(big, 3, 4, out);
  ASSERT_EQ(out.size(), 1u);
  EXPECT_NEAR(std::abs(area(out)), std::abs(area(small)), 1e-6);
  out.clear();
  clip::Region(big).cut(small, 300, 4, out);
  clip::Region({}).cut(small, 0, 0, out);
  EXPECT_TRUE(out.empty());
}

// Every pattern of the game's wraps on the parts that take them.
TEST(Clip, CutsTheRealPatterns) {
  const auto shape = [](std::uint32_t rings, const std::uint16_t*& ring, const std::int16_t*& at, double k) {
    Shape s;
    for (std::uint32_t i = 0; i < rings; ++i) {
      Ring& r = s.emplace_back();
      for (int n = *ring++; n; --n, at += 2) r.push_back({at[0] * k, at[1] * std::abs(k)});
    }
    return s;
  };
  std::vector<const WrapPlace*> places;
  for (const GunArt& g : art())
    for (const PartArt& p : g.pieces)
      if (p.wrap) places.push_back(p.wrap);
  std::mt19937 rng(3);
  std::size_t n = 0, tried = 0, wrong = 0;
  std::map<std::string, int> bad;
  for (const Wrap& w : allWraps())
    for (int times = 0; times < 12; ++times) {
      const WrapPlace& place = *places[(n += 37) % places.size()];
      auto ring = place.rings.data();
      auto at = place.points.data();
      const Shape own = shape(place.layers[0].rings, ring, at, 1);
      const clip::Region region(own);
      const auto box = region.box();
      ring = w.rings.data(), at = w.points.data();
      const double tile = 700, dx = (box.x0 + box.x1) / 2 + tile / 2 + 0.1937, dy = (box.y0 + box.y1) / 2 - tile / 2 + 0.1713;
      std::uniform_real_distribution<double> x(box.x0, box.x1), y(box.y0, box.y1);
      for (const ArtLayer& l : w.layers) {
        const Shape pattern = shape(l.rings, ring, at, -tile / 4096);
        Shape out;
        region.cut(pattern, dx, dy, out);
        for (int i = 0; i < 200; ++i, ++tried) {
          const Point p{x(rng), y(rng)};
          const bool both = turns(own, p) && turns(pattern, {p.x - dx, p.y - dy});
          if ((turns(out, p) != 0) != both) ++wrong, ++bad[w.name];
        }
      }
    }
  EXPECT_LT(wrong, tried / 5000) << [&] { std::string s; for (auto& [k, v] : bad) s += k + " " + std::to_string(v) + ", "; return s; }();
}
