#include "preview/gun_art.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace {

// The file: this header, the tables in the order of the counts, then the texts.
struct Header {
  char magic[4];
  std::uint32_t zero;
  std::uint32_t guns, parts, arts, moves, layers, rings, values, chars;
};
struct GunRecord {
  std::uint64_t picture;
  std::uint32_t weapon, name, firstPart, parts;
};
struct PartRecord {
  std::uint32_t part, name, art, firstMove, moves;
};
struct ArtRecord {
  std::uint32_t firstLayer, layers, firstRing, rings, firstValue, values, under, order;
};
static_assert(sizeof(Header) == 40 && sizeof(GunRecord) == 24 && sizeof(PartRecord) == 20 &&
              sizeof(ArtRecord) == 32 && sizeof(ArtLayer) == 8 && sizeof(PartMove) == 8);

constexpr std::size_t kMaxFills = 62;  // a style number takes one byte

std::vector<GunArt> gGuns;
std::vector<PartArt> gParts;

struct Reader {
  std::span<const std::byte> left;
  bool ok = true;
  template <class T>
  std::span<const T> take(std::size_t n) {
    if (!ok || n > left.size() / sizeof(T) ||
        reinterpret_cast<std::uintptr_t>(left.data()) % alignof(T)) {
      ok = false;
      return {};
    }
    const std::span<const T> s{reinterpret_cast<const T*>(left.data()), n};
    left = left.subspan(n * sizeof(T));
    return s;
  }
};

template <class T>
bool part(std::span<const T> all, std::uint32_t first, std::uint32_t n, std::span<const T>& out) {
  if (first > all.size() || n > all.size() - first) return false;
  out = all.subspan(first, n);
  return true;
}

}  // namespace

bool loadGunArt(std::span<const std::byte> file) {
  gGuns.clear();
  gParts.clear();
  Reader r{file};
  const auto head = r.take<Header>(1);
  if (!r.ok || std::memcmp(head[0].magic, "WPA1", 4) != 0) return false;
  const Header& h = head[0];
  const auto guns = r.take<GunRecord>(h.guns);
  const auto parts = r.take<PartRecord>(h.parts);
  const auto arts = r.take<ArtRecord>(h.arts);
  const auto moves = r.take<PartMove>(h.moves);
  const auto layers = r.take<ArtLayer>(h.layers);
  const auto rings = r.take<std::uint16_t>(h.rings);
  const auto values = r.take<std::int16_t>(h.values);
  const auto chars = r.take<char>(h.chars);
  if (!r.ok || chars.empty() || chars.back() != 0) return false;

  std::vector<PartArt> p;
  std::vector<GunArt> g;
  p.reserve(parts.size());
  for (const PartRecord& q : parts) {
    if (q.name >= chars.size() || q.art >= arts.size()) return false;
    const ArtRecord& a = arts[q.art];
    PartArt o{q.part, &chars[q.name], a.order, a.under, {}, {}, {}, {}};
    if (!part(layers, a.firstLayer, a.layers, o.layers) || a.under > a.layers ||
        !part(rings, a.firstRing, a.rings, o.rings) ||
        !part(values, a.firstValue, a.values, o.points) ||
        !part(moves, q.firstMove, q.moves, o.moves))
      return false;
    std::uint64_t ringSum = 0, pointSum = 0;
    for (const ArtLayer& l : o.layers) ringSum += l.rings;
    for (std::uint16_t n : o.rings) pointSum += n;
    if (ringSum != o.rings.size() || pointSum * 2 != o.points.size()) return false;
    p.push_back(o);
  }
  for (const GunRecord& q : guns) {
    GunArt o{q.weapon, nullptr, q.picture, {}};
    if (q.name >= chars.size() || !part(std::span<const PartArt>(p), q.firstPart, q.parts, o.parts))
      return false;
    o.name = &chars[q.name];
    g.push_back(o);
  }
  gParts = std::move(p);  // keeps its place in memory, so the guns' views stay good
  gGuns = std::move(g);
  return true;
}

std::span<const GunArt> allGunArt() { return gGuns; }

const GunArt* gunWithPicture(std::uint64_t picture) {
  const auto g = std::ranges::find(gGuns, picture, &GunArt::hudPicture);
  return g == gGuns.end() ? nullptr : &*g;
}

Drawing drawParts(std::span<const PartArt* const> parts, float scale) {
  std::vector<const PartArt*> sorted(parts.begin(), parts.end());
  std::ranges::stable_sort(sorted, {}, &PartArt::order);
  const float k = scale / 8;
  ShapePainter p;
  const auto draw = [&](const PartArt& a, bool rim) {
    int dx = 0, dy = 0;
    for (const PartMove& m : a.moves)
      if (std::ranges::find(sorted, m.with, &PartArt::part) != sorted.end()) dx += m.dx, dy += m.dy;
    std::size_t point = 0, ring = 0, layer = 0;
    for (const ArtLayer& l : a.layers) {
      const bool wanted = (layer++ < a.under) == rim && p.fillLayer(l.argb, kMaxFills);
      for (std::uint32_t i = 0; i < l.rings; ++i, ++ring)
        for (int n = 0; n < a.rings[ring]; ++n, point += 2) {
          if (!wanted) continue;
          const float x = (a.points[point] + dx) * k, y = (a.points[point + 1] + dy) * k;
          n ? p.line(x, y) : p.move(x, y);
        }
    }
  };
  for (const PartArt* a : sorted) draw(*a, true);
  for (const PartArt* a : sorted) draw(*a, false);
  return p.finish();
}
