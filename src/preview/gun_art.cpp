#include "preview/gun_art.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace {

// The file: this header, the tables in the order of the counts, then the texts.
struct Header {
  char magic[4];
  std::uint32_t kits;  // their table comes after the skins
  std::uint32_t guns, parts, pieces, fits, skins, arts, moves, layers, numbers, rings, values, chars;
};
struct GunRecord {
  std::uint64_t picture, wheelPicture;
  std::uint32_t weapon, item, name, firstPart, parts, firstPiece, pieces, firstFit, fits;
  float scale, x0, y0, width;
  std::uint32_t zero;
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
  std::uint32_t gun, name, art, wheelArt, firstKey, keys, firstKit, kit, firstCover, covers;
};
struct KitRecord {
  std::uint32_t kit, firstPart, parts;
};
struct ArtRecord {
  std::uint32_t firstLayer, layers, firstRing, rings, firstValue, values, under, order;
};
static_assert(sizeof(Header) == 56 && sizeof(GunRecord) == 72 && sizeof(PartRecord) == 20 &&
              sizeof(PieceRecord) == 24 && sizeof(FitRecord) == 20 && sizeof(SkinRecord) == 40 && sizeof(KitRecord) == 12 &&
              sizeof(ArtRecord) == 32 && sizeof(ArtLayer) == 8 && sizeof(PartMove) == 8);

constexpr std::size_t kMaxFills = 62;  // a style number takes one byte

std::vector<GunArt> gGuns;
std::vector<PartArt> gParts, gPieces;
std::vector<std::int32_t> gPlain;
std::vector<Fit> gFits;
std::vector<PaintedGun> gPainted;
std::vector<Kit> gKits;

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
  gKits.clear();
  Reader r{file};
  const auto head = r.take<Header>(1);
  if (!r.ok || std::memcmp(head[0].magic, "WPA5", 4) != 0) return false;
  const Header& h = head[0];
  const auto guns = r.take<GunRecord>(h.guns);
  const auto parts = r.take<PartRecord>(h.parts);
  const auto pieces = r.take<PieceRecord>(h.pieces);
  const auto fits = r.take<FitRecord>(h.fits);
  const auto skins = r.take<SkinRecord>(h.skins);
  const auto kits = r.take<KitRecord>(h.kits);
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
    GunArt o{q.weapon, nullptr, q.picture, q.item, {q.wheelPicture, q.scale, q.x0, q.y0, q.width}, {}, {}, {}, {}};
    if (!(q.scale > 0) || !(q.width > 0)) return false;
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
    PaintedGun o{&g[q.gun], {}, {}, {}, {}, {}};  // g does not grow any more
    if (!readArt(0, q.name, q.art, o.art) || !readArt(0, q.name, q.wheelArt, o.wheelArt) ||
        !slice(numbers, q.firstKey, q.keys, o.key) ||
        !slice(numbers, q.firstKit, q.kit, o.kit) ||
        !slice(numbers, q.firstCover, q.covers, o.cover) || o.key.empty())
      return false;
    u.push_back(o);
  }
  std::vector<Kit> k;
  for (const KitRecord& q : kits)
    if (k.push_back({q.kit, {}}); !slice(numbers, q.firstPart, q.parts, k.back().parts)) return false;
  // Moving keeps their places in memory, so the guns' views stay good.
  gParts = std::move(p);
  gPieces = std::move(s);
  gPlain = std::move(plain);
  gFits = std::move(f);
  gGuns = std::move(g);
  gPainted = std::move(u);
  gKits = std::move(k);
  return true;
}

std::span<const GunArt> allGunArt() { return gGuns; }
std::span<const PaintedGun> allPaintedGuns() { return gPainted; }
std::span<const Kit> allKits() { return gKits; }

std::vector<std::uint32_t> withoutKits(std::span<const std::uint32_t> fitted) {
  std::vector<std::uint32_t> out;
  const auto add = [&](std::uint32_t n) {
    if (std::ranges::find(out, n) == out.end()) out.push_back(n);
  };
  for (std::uint32_t n : fitted) {
    const auto k = std::ranges::find(gKits, n, &Kit::number);
    if (k == gKits.end()) add(n);
    else std::ranges::for_each(k->parts, add);
  }
  return out;
}

const GunArt* gunWithPicture(std::uint64_t picture) {
  const auto g = std::ranges::find(gGuns, picture, &GunArt::hudPicture);
  return g == gGuns.end() ? nullptr : &*g;
}

const GunArt* gunWithWheelPicture(std::uint64_t picture) {
  const auto g = std::ranges::find(gGuns, picture, [](const GunArt& x) { return x.wheel.picture; });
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

// Whether the rules among its moves let a part show with these fitted.
bool showsWith(const PartArt& p, std::span<const std::uint32_t> fitted) {
  bool needs = false, met = false;
  for (const PartMove& m : p.moves) {
    if (m.dx != PartMove::kRule) continue;
    const bool there = has(fitted, m.with);
    if (m.dy == 0 && there) return false;
    if (m.dy != 0) needs = true, met |= there;
  }
  return !needs || met;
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
    if (showsWith(*p, fitted) && std::ranges::find(out, &*p) == out.end()) out.push_back(&*p);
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
      if (p != gun.parts.end() && showsWith(*p, fitted) &&
          std::ranges::find(o.parts, &*p) == o.parts.end())
        o.parts.push_back(&*p);
    }
    return o;
  }
  for (std::size_t i = 0; i < gun.pieces.size(); ++i) {
    const PartArt& p = gun.pieces[i];
    const bool on = gun.plain[i] >= 0 ? !(removed >> gun.plain[i] & 1)
                                      : std::ranges::find(as, p.part) != as.end();
    if (on && showsWith(p, fitted)) o.parts.push_back(&p);
  }
  return o;
}

Drawing drawParts(std::span<const PartArt* const> parts, const Placing& at,
                  std::span<const std::uint32_t> unseen) {
  std::vector<const PartArt*> sorted(parts.begin(), parts.end());
  std::ranges::stable_sort(sorted, {}, &PartArt::order);
  const float kx = at.xScale / 8, ky = at.yScale / 8;
  // Mirrored outlines are drawn backwards, so that holes and outlines run the same ways as ever.
  const bool backwards = kx * ky < 0;
  ShapePainter p;
  const auto draw = [&](const PartArt& a, bool rim) {
    int dx = 0, dy = 0;
    for (const PartMove& m : a.moves)
      if (m.dx != PartMove::kRule &&
          (has(unseen, m.with) ||
           std::ranges::find(sorted, m.with, &PartArt::part) != sorted.end()))
        dx += m.dx, dy += m.dy;
    std::size_t point = 0, ring = 0, layer = 0;
    for (const ArtLayer& l : a.layers) {
      const bool wanted = (layer++ < a.under) == rim;
      if (wanted) p.fillLayer(l.argb, kMaxFills);
      for (std::uint32_t i = 0; i < l.rings; ++i, ++ring)
        for (int n = 0, all = a.rings[ring]; n < all; ++n, point += 2) {
          if (!wanted) continue;
          const std::size_t from = backwards ? point + 2 * (all - 1 - 2 * n) : point;
          const float x = (a.points[from] + dx) * kx + at.x0,
                      y = (a.points[from + 1] + dy) * ky + at.y0;
          n ? p.line(x, y) : p.move(x, y);
        }
    }
  };
  for (const PartArt* a : sorted) draw(*a, true);
  for (const PartArt* a : sorted) draw(*a, false);
  return p.finish();
}

Drawing drawParts(std::span<const PartArt* const> parts, float scale,
                  std::span<const std::uint32_t> unseen) {
  return drawParts(parts, Placing{scale, scale}, unseen);
}

Drawing drawFitted(const FittedArt& art, float scale) {
  return drawParts(art.parts, scale, art.painted ? art.unique->kit : std::span<const std::uint32_t>{});
}

Drawing drawOnWheel(const GunArt& gun, const FittedArt& art, float scale) {
  const WheelPicture& w = gun.wheel;
  const Placing at{-w.scale * scale, w.scale * scale, (w.scale * GunArt::width + w.x0) * scale,
                   w.y0 * scale};
  if (!art.painted) return drawParts(art.parts, at);
  std::vector<const PartArt*> parts = art.parts;
  std::ranges::replace(parts, &art.unique->art, &art.unique->wheelArt);
  return drawParts(parts, at, art.unique->kit);
}
