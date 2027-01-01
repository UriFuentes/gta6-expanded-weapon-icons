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
  std::uint32_t guns, parts, pieces, fits, skins, arts, moves, layers, numbers, rings, values, chars;
};
struct GunRecord {
  std::uint64_t picture;
  std::uint32_t weapon, name, firstPart, parts, firstPiece, pieces, firstFit, fits;
};
struct PartRecord {
  std::uint32_t part, name, art, firstMove, moves;
};
struct PieceRecord {
  std::uint32_t part;
  std::int32_t plain;
  std::uint32_t name, art, firstMove, moves;
};
struct FitRecord {
  std::uint32_t part, as, name, removes, replaces;
};
struct SkinRecord {
  std::uint32_t gun, name, art, firstKey, keys, firstKit, kit, firstCover, covers;
};
struct ArtRecord {
  std::uint32_t firstLayer, layers, firstRing, rings, firstValue, values, under, order;
};
static_assert(sizeof(Header) == 56 && sizeof(GunRecord) == 40 && sizeof(PartRecord) == 20 &&
              sizeof(PieceRecord) == 24 && sizeof(FitRecord) == 20 && sizeof(SkinRecord) == 36 &&
              sizeof(ArtRecord) == 32 && sizeof(ArtLayer) == 8 && sizeof(PartMove) == 8);

constexpr std::size_t kMaxFills = 62;  // a style number takes one byte

std::vector<GunArt> gGuns;
std::vector<PartArt> gParts, gPieces;
std::vector<std::int32_t> gPlain;
std::vector<Fit> gFits;
std::vector<PaintedGun> gPainted;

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
bool slice(std::span<const T> all, std::uint32_t first, std::uint32_t n, std::span<const T>& out) {
  if (first > all.size() || n > all.size() - first) return false;
  out = all.subspan(first, n);
  return true;
}

}  // namespace

bool loadGunArt(std::span<const std::byte> file) {
  gGuns.clear();
  gPainted.clear();
  Reader r{file};
  const auto head = r.take<Header>(1);
  if (!r.ok || std::memcmp(head[0].magic, "WPA3", 4) != 0) return false;
  const Header& h = head[0];
  const auto guns = r.take<GunRecord>(h.guns);
  const auto parts = r.take<PartRecord>(h.parts);
  const auto pieces = r.take<PieceRecord>(h.pieces);
  const auto fits = r.take<FitRecord>(h.fits);
  const auto skins = r.take<SkinRecord>(h.skins);
  const auto arts = r.take<ArtRecord>(h.arts);
  const auto moves = r.take<PartMove>(h.moves);
  const auto layers = r.take<ArtLayer>(h.layers);
  const auto numbers = r.take<std::uint32_t>(h.numbers);
  const auto rings = r.take<std::uint16_t>(h.rings);
  const auto values = r.take<std::int16_t>(h.values);
  const auto chars = r.take<char>(h.chars);
  if (!r.ok || chars.empty() || chars.back() != 0) return false;

  std::vector<PartArt> p, s;
  std::vector<std::int32_t> plain;
  std::vector<Fit> f;
  std::vector<GunArt> g;
  std::vector<PaintedGun> u;
  const auto readArt = [&](std::uint32_t part, std::uint32_t name, std::uint32_t art, PartArt& o) {
    if (name >= chars.size() || art >= arts.size()) return false;
    const ArtRecord& a = arts[art];
    o = {part, &chars[name], a.order, a.under, {}, {}, {}, {}};
    if (!slice(layers, a.firstLayer, a.layers, o.layers) || a.under > a.layers ||
        !slice(rings, a.firstRing, a.rings, o.rings) ||
        !slice(values, a.firstValue, a.values, o.points))
      return false;
    std::uint64_t ringSum = 0, pointSum = 0;
    for (const ArtLayer& l : o.layers) ringSum += l.rings;
    for (std::uint16_t n : o.rings) pointSum += n;
    return ringSum == o.rings.size() && pointSum * 2 == o.points.size();
  };
  const auto read = [&](const auto& q, std::vector<PartArt>& to) {
    PartArt o{};
    if (!readArt(q.part, q.name, q.art, o) || !slice(moves, q.firstMove, q.moves, o.moves))
      return false;
    to.push_back(o);
    return true;
  };
  for (const PartRecord& q : parts)
    if (!read(q, p)) return false;
  for (const PieceRecord& q : pieces) {
    if (!read(q, s) || q.plain >= 32) return false;
    plain.push_back(q.plain);
  }
  for (const FitRecord& q : fits) {
    if (q.name >= chars.size()) return false;
    f.push_back({q.part, q.as, &chars[q.name], q.removes, q.replaces != 0});
  }
  for (const GunRecord& q : guns) {
    GunArt o{q.weapon, nullptr, q.picture, {}, {}, {}, {}};
    if (q.name >= chars.size() || !slice(std::span<const PartArt>(p), q.firstPart, q.parts, o.parts) ||
        !slice(std::span<const PartArt>(s), q.firstPiece, q.pieces, o.pieces) ||
        !slice(std::span<const std::int32_t>(plain), q.firstPiece, q.pieces, o.plain) ||
        !slice(std::span<const Fit>(f), q.firstFit, q.fits, o.fits))
      return false;
    o.name = &chars[q.name];
    g.push_back(o);
  }
  for (const SkinRecord& q : skins) {
    if (q.gun >= g.size()) return false;
    PaintedGun o{&g[q.gun], {}, {}, {}, {}};  // g does not grow any more
    if (!readArt(0, q.name, q.art, o.art) || !slice(numbers, q.firstKey, q.keys, o.key) ||
        !slice(numbers, q.firstKit, q.kit, o.kit) ||
        !slice(numbers, q.firstCover, q.covers, o.cover) || o.key.empty())
      return false;
    u.push_back(o);
  }
  // Moving keeps their places in memory, so the guns' views stay good.
  gParts = std::move(p);
  gPieces = std::move(s);
  gPlain = std::move(plain);
  gFits = std::move(f);
  gGuns = std::move(g);
  gPainted = std::move(u);
  return true;
}

std::span<const GunArt> allGunArt() { return gGuns; }
std::span<const PaintedGun> allPaintedGuns() { return gPainted; }

const GunArt* gunWithPicture(std::uint64_t picture) {
  const auto g = std::ranges::find(gGuns, picture, &GunArt::hudPicture);
  return g == gGuns.end() ? nullptr : &*g;
}

namespace {

bool has(std::span<const std::uint32_t> all, std::uint32_t n) {
  return std::ranges::find(all, n) != all.end();
}

const Fit* fitOf(const GunArt& gun, std::uint32_t part) {
  const auto f = std::ranges::find(gun.fits, part, &Fit::part);
  return f == gun.fits.end() ? nullptr : &*f;
}

// The gun in its own paint with what was added to it, if that still shows it as it is.
bool inItsPaint(const PaintedGun& u, std::span<const std::uint32_t> fitted,
                std::vector<const PartArt*>& out) {
  const GunArt& gun = *u.gun;
  for (std::uint32_t n : u.kit)
    if (!has(fitted, n) && fitOf(gun, n)) return false;
  out.push_back(&u.art);
  for (std::uint32_t n : fitted) {
    if (has(u.kit, n)) continue;
    if (has(u.cover, n)) return false;
    const Fit* f = fitOf(gun, n);
    if (!f) continue;
    const auto p = std::ranges::find(gun.parts, n, &PartArt::part);
    if (f->replaces || p == gun.parts.end()) return false;
    if (std::ranges::find(out, &*p) == out.end()) out.push_back(&*p);
  }
  return true;
}

}  // namespace

FittedArt fittedArt(const GunArt& gun, std::span<const std::uint32_t> fitted) {
  FittedArt o;
  for (const PaintedGun& u : gPainted)
    if (u.gun->weapon == gun.weapon &&
        std::ranges::all_of(u.key, [&](std::uint32_t n) { return has(fitted, n); }))
      o.unique = &u;
  if (o.unique) {
    o.whole = o.painted = inItsPaint(*o.unique, fitted, o.parts);
    if (o.painted) return o;
    o.parts.clear();
  }
  std::uint32_t removed = 0;
  std::vector<std::uint32_t> as;
  for (std::uint32_t n : fitted) {
    const Fit* f = fitOf(gun, n);
    if (!f) continue;
    o.whole |= f->replaces;
    removed |= f->removes;
    as.push_back(f->as);
  }
  if (!o.whole) {
    for (std::uint32_t n : fitted) {
      const auto p = std::ranges::find(gun.parts, n, &PartArt::part);
      if (p != gun.parts.end() && std::ranges::find(o.parts, &*p) == o.parts.end())
        o.parts.push_back(&*p);
    }
    return o;
  }
  for (std::size_t i = 0; i < gun.pieces.size(); ++i) {
    const PartArt& p = gun.pieces[i];
    const bool on = gun.plain[i] >= 0 ? !(removed >> gun.plain[i] & 1)
                                      : std::ranges::find(as, p.part) != as.end();
    if (on) o.parts.push_back(&p);
  }
  return o;
}

Drawing drawParts(std::span<const PartArt* const> parts, float scale,
                  std::span<const std::uint32_t> unseen) {
  std::vector<const PartArt*> sorted(parts.begin(), parts.end());
  std::ranges::stable_sort(sorted, {}, &PartArt::order);
  const float k = scale / 8;
  ShapePainter p;
  const auto draw = [&](const PartArt& a, bool rim) {
    int dx = 0, dy = 0;
    for (const PartMove& m : a.moves)
      if (has(unseen, m.with) ||
          std::ranges::find(sorted, m.with, &PartArt::part) != sorted.end())
        dx += m.dx, dy += m.dy;
    std::size_t point = 0, ring = 0, layer = 0;
    for (const ArtLayer& l : a.layers) {
      const bool wanted = (layer++ < a.under) == rim;
      if (wanted) p.fillLayer(l.argb, kMaxFills);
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

Drawing drawFitted(const FittedArt& art, float scale) {
  return drawParts(art.parts, scale, art.painted ? art.unique->kit : std::span<const std::uint32_t>{});
}
