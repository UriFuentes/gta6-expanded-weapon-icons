#include "preview/gun_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>
#include <vector>

#include "core/clip.h"

namespace {

// The file: this header, the tables in the order of the counts, then the texts.
struct Header {
  char magic[4];
  std::uint32_t kits;  // their table comes after the skins
  std::uint32_t guns, parts, pieces, fits, skins, arts, moves, layers, numbers, rings, values, chars;
  std::uint32_t paints;  // their table comes after the kits
  std::uint32_t wraps;   // after the paints, and then where they go on each piece
};
struct GunRecord {
  std::uint64_t picture, wheelPicture;
  std::uint32_t weapon, item, name, firstPart, parts, firstPiece, pieces, firstFit, fits;
  float scale, x0, y0, width, tile;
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
struct PaintRecord {
  std::uint32_t paint, rgb, area, name;
};
struct WrapRecord {
  std::uint32_t wrap;
  float per;
  std::uint32_t art;
};
struct PlaceRecord {
  std::int32_t art;  // -1: no wrap goes there
  std::int16_t x, y;
};
struct ArtRecord {
  std::uint32_t firstLayer, layers, firstRing, rings, firstValue, values, under, order;
};
static_assert(sizeof(Header) == 64 && sizeof(GunRecord) == 72 && sizeof(PartRecord) == 20 &&
              sizeof(PieceRecord) == 24 && sizeof(FitRecord) == 20 && sizeof(SkinRecord) == 40 && sizeof(KitRecord) == 12 &&
              sizeof(PaintRecord) == 16 && sizeof(WrapRecord) == 12 && sizeof(PlaceRecord) == 8 &&
              sizeof(ArtRecord) == 32 && sizeof(ArtLayer) == 8 && sizeof(PartMove) == 8);

constexpr std::uint32_t kNoArt = 0xFFFFFFFF;  // of a unique gun
constexpr std::size_t kMaxFills = 62;  // a style number takes one byte

std::vector<GunArt> gGuns;
std::vector<PartArt> gParts, gPieces;
std::vector<std::int32_t> gPlain;
std::vector<Fit> gFits;
std::vector<PaintedGun> gPainted;
std::vector<PaintedGun> gUndrawn;  // those of a file without their drawings
std::vector<Kit> gKits;
std::vector<Paint> gPaints;  // by number
std::vector<Wrap> gWraps;    // by number
std::vector<WrapPlace> gPlaces;  // one for each piece, without layers where none goes

// The Mediator takes the stocks of the Duke 556 with a receiver that ends in the stub for a pistol
// grip, but the art file has no grip for it. This is the Duke 556's own, put over that stub.
struct AddedGrip {
  std::uint32_t item = 0;  // the gun, or 0 if the art needs no help
  PartArt art;
  std::vector<std::int16_t> points;
} gGrip;
constexpr std::uint32_t kMediator = 0xE685E32F, kDuke556 = 0x298D4E30;
constexpr std::uint32_t kGripStocks[]{0x4F6A9BD7, 0x7C9FF641};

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

const PartArt* pieceNamed(const GunArt& gun, std::string_view end) {
  const auto p = std::ranges::find_if(gun.pieces, [&](const PartArt& a) { return std::string_view(a.name).ends_with(end); });
  return p == gun.pieces.end() ? nullptr : &*p;
}

void addGrip() {
  gGrip.item = 0;
  const auto gun = std::ranges::find(gGuns, kMediator, &GunArt::item);
  const auto duke = std::ranges::find(gGuns, kDuke556, &GunArt::item);
  if (gun == gGuns.end() || duke == gGuns.end()) return;
  const PartArt* grip = pieceNamed(*duke, "ar_duke_01_pgrip_01");
  const auto isStock = [](const PartArt& a) { return std::ranges::find(kGripStocks, a.part) != std::end(kGripStocks); };
  std::uint32_t order = 0;  // right over the receiver, which has the largest piece of the stock
  std::size_t most = 0;
  for (const PartArt& a : gun->pieces) {
    if (std::string_view(a.name).find("grip") != std::string_view::npos) return;  // the art has one by now
    if (isStock(a) && a.points.size() > most) most = a.points.size();
  }
  for (const PartArt& a : gun->pieces)
    if (isStock(a) && a.points.size() * 2 > most) order = std::max(order, a.order);
  if (!grip || !most) return;
  // Both in eighths of a pixel: where the front of the grip meets the receiver, and the size of the
  // same stock on both guns.
  constexpr float kScale = 0.981f, kFromX = 2968, kFromY = 496, kToX = 2840, kToY = 478;
  gGrip.points.clear();
  for (std::size_t i = 0; i + 1 < grip->points.size(); i += 2) {
    gGrip.points.push_back(static_cast<std::int16_t>(std::lround((grip->points[i] - kFromX) * kScale + kToX)));
    gGrip.points.push_back(static_cast<std::int16_t>(std::lround((grip->points[i + 1] - kFromY) * kScale + kToY)));
  }
  gGrip.art = *grip;
  gGrip.art.part = 0;
  gGrip.art.order = order;
  gGrip.art.points = gGrip.points;
  gGrip.art.moves = {};
  gGrip.art.wrap = nullptr;
  gGrip.item = kMediator;
}

}  // namespace

bool loadGunArt(std::span<const std::byte> file) {
  gGuns.clear();
  gPainted.clear();
  gUndrawn.clear();
  gKits.clear();
  gPaints.clear();
  gWraps.clear();
  Reader r{file};
  const auto head = r.take<Header>(1);
  if (!r.ok || std::memcmp(head[0].magic, "WPA7", 4) != 0) return false;
  const Header& h = head[0];
  const auto guns = r.take<GunRecord>(h.guns);
  const auto parts = r.take<PartRecord>(h.parts);
  const auto pieces = r.take<PieceRecord>(h.pieces);
  const auto fits = r.take<FitRecord>(h.fits);
  const auto skins = r.take<SkinRecord>(h.skins);
  const auto kits = r.take<KitRecord>(h.kits);
  const auto paints = r.take<PaintRecord>(h.paints);
  const auto wraps = r.take<WrapRecord>(h.wraps);
  const auto places = r.take<PlaceRecord>(h.pieces);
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
  std::vector<PaintedGun> u, undrawn;
  const auto readArt = [&](std::uint32_t part, std::uint32_t name, std::uint32_t art, PartArt& o) {
    if (name >= chars.size() || art >= arts.size()) return false;
    const ArtRecord& a = arts[art];
    o = {part, &chars[name], a.order, a.under, {}, {}, {}, {}};
    if (!slice(layers, a.firstLayer, a.layers, o.layers) || a.under > a.layers ||
        !slice(rings, a.firstRing, a.rings, o.rings) ||
        !slice(values, a.firstValue, a.values, o.points))
      return false;
    std::uint64_t ringSum = 0, pointSum = 0;
    for (const ArtLayer& l : o.layers) {
      if (l.area > GunPaint{}.size()) return false;
      ringSum += l.rings;
    }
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
  std::vector<WrapPlace> w(pieces.size());  // does not grow: the pieces point into it
  for (std::size_t i = 0; i < pieces.size(); ++i) {
    const PieceRecord& q = pieces[i];
    if (!read(q, s) || q.plain >= 32) return false;
    plain.push_back(q.plain);
    PartArt o{};
    if (places[i].art < 0) continue;
    if (!readArt(0, q.name, static_cast<std::uint32_t>(places[i].art), o) || o.layers.empty()) return false;
    w[i] = {static_cast<float>(places[i].x), static_cast<float>(places[i].y), o.layers, o.rings, o.points};
    s.back().wrap = &w[i];
  }
  for (const FitRecord& q : fits) {
    if (q.name >= chars.size()) return false;
    f.push_back({q.part, q.as, &chars[q.name], q.removes, q.replaces != 0});
  }
  for (const GunRecord& q : guns) {
    GunArt o{q.weapon, nullptr, q.picture, q.item, {q.wheelPicture, q.scale, q.x0, q.y0, q.width}, {}, {}, {}, {}, q.tile};
    if (!(q.scale > 0) || !(q.width > 0) || !(q.tile >= 8)) return false;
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
    const bool drawn = q.art != kNoArt;
    if ((drawn && (!readArt(0, q.name, q.art, o.art) || !readArt(0, q.name, q.wheelArt, o.wheelArt))) ||
        !slice(numbers, q.firstKey, q.keys, o.key) ||
        !slice(numbers, q.firstKit, q.kit, o.kit) ||
        !slice(numbers, q.firstCover, q.covers, o.cover) || o.key.empty())
      return false;
    (drawn ? u : undrawn).push_back(o);
  }
  std::vector<Kit> k;
  for (const KitRecord& q : kits)
    if (k.push_back({q.kit, {}}); !slice(numbers, q.firstPart, q.parts, k.back().parts)) return false;
  std::vector<Paint> c;
  for (const PaintRecord& q : paints) {
    const std::uint32_t area = q.area & ~Paint::kFinish;
    if (q.name >= chars.size() || (area >= GunPaint{}.size() && area != Paint::kWrap) ||
        (!c.empty() && c.back().number >= q.paint))
      return false;
    c.push_back({q.paint, q.rgb, q.area, &chars[q.name]});
  }
  std::vector<Wrap> v;
  for (const WrapRecord& q : wraps) {
    PartArt o{};
    const auto name = std::ranges::find(c, q.wrap, &Paint::number);
    if (name == c.end() || name->area != Paint::kWrap || !(q.per >= 0.25f && q.per <= 4) ||
        !readArt(0, 0, q.art, o) || o.layers.empty() || (!v.empty() && v.back().number >= q.wrap))
      return false;
    v.push_back({q.wrap, name->name, q.per, o.layers, o.rings, o.points});
  }
  // Moving keeps their places in memory, so the guns' views stay good.
  gParts = std::move(p);
  gPieces = std::move(s);
  gPlain = std::move(plain);
  gFits = std::move(f);
  gGuns = std::move(g);
  gPainted = std::move(u);
  gUndrawn = std::move(undrawn);
  gKits = std::move(k);
  gPaints = std::move(c);
  gWraps = std::move(v);
  gPlaces = std::move(w);
  addGrip();
  return true;
}

std::span<const GunArt> allGunArt() { return gGuns; }
std::span<const PaintedGun> allPaintedGuns() { return gPainted; }
std::span<const Kit> allKits() { return gKits; }
std::span<const Paint> allPaints() { return gPaints; }
std::span<const Wrap> allWraps() { return gWraps; }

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
  std::sort(out.begin() + 1, out.end());
  return true;
}

const Paint* paintOf(std::uint32_t number) {
  const auto p = std::ranges::lower_bound(gPaints, number, {}, &Paint::number);
  return p == gPaints.end() || p->number != number ? nullptr : &*p;
}

// What is fitted to the gun's paint areas. Finish and colour of one area are two items.
GunPaint paintOn(std::span<const std::uint32_t> fitted) {
  GunPaint o{};
  for (const bool finish : {true, false})
    for (std::uint32_t n : fitted) {
      const Paint* p = paintOf(n);
      if (!p || p->area == Paint::kWrap) continue;
      if (((p->area & Paint::kFinish) != 0) == finish) o[p->area & ~Paint::kFinish] = 0xFF000000 | p->rgb;
    }
  return o;
}

const Wrap* wrapOn(std::span<const std::uint32_t> fitted) {
  for (std::uint32_t n : fitted) {
    const auto w = std::ranges::lower_bound(gWraps, n, {}, &Wrap::number);
    if (w != gWraps.end() && w->number == n) return &*w;
  }
  return nullptr;
}

// The paint that shows on these parts.
GunPaint shownOn(std::span<const PartArt* const> parts, const GunPaint& paint) {
  GunPaint o{};
  if (paint == o) return o;
  for (const PartArt* p : parts)
    for (const ArtLayer& l : p->layers)
      if (l.area) o[l.area - 1] = paint[l.area - 1];
  return o;
}

}  // namespace

namespace {

// What paint was added to the gun. Where unique guns keep the normal icon, the ordinary paints that
// one came with do not count.
std::vector<std::uint32_t> addedPaint(const GunArt& gun, std::span<const std::uint32_t> fitted) {
  std::vector<std::uint32_t> o(fitted.begin(), fitted.end());
  for (const PaintedGun& u : gUndrawn)
    if (u.gun->weapon == gun.weapon && std::ranges::all_of(u.key, [&](std::uint32_t n) { return has(fitted, n); }))
      std::erase_if(o, [&](std::uint32_t n) { return has(u.kit, n); });
  return o;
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
  // The gun in pieces.
  std::vector<const PartArt*> pieces;
  for (std::size_t i = 0; i < gun.pieces.size(); ++i) {
    const PartArt& p = gun.pieces[i];
    const bool on = gun.plain[i] >= 0 ? !(removed >> gun.plain[i] & 1)
                                      : std::ranges::find(as, p.part) != as.end();
    if (on && showsWith(p, fitted)) pieces.push_back(&p);
  }
  if (gGrip.item && gun.item == gGrip.item &&
      std::ranges::any_of(kGripStocks, [&](std::uint32_t n) { return std::ranges::find(as, n) != as.end(); }))
    pieces.push_back(&gGrip.art);
  const auto added = addedPaint(gun, fitted);
  o.paint = shownOn(pieces, paintOn(added));
  if (const Wrap* w = wrapOn(added); w && std::ranges::any_of(pieces, [](const PartArt* p) { return p->wrap; }))
    o.wrap = {w, gun.tile / w->per};
  o.whole |= o.paint != GunPaint{} || o.wrap.wrap;
  if (!o.whole) {
    for (std::uint32_t n : fitted) {
      const auto p = std::ranges::find(gun.parts, n, &PartArt::part);
      if (p != gun.parts.end() && showsWith(*p, fitted) &&
          std::ranges::find(o.parts, &*p) == o.parts.end())
        o.parts.push_back(&*p);
    }
    // The inventory and the gun in hand list the same parts in different orders.
    std::ranges::sort(o.parts);
    return o;
  }
  o.parts = std::move(pieces);
  return o;
}

std::uint32_t painted(std::uint32_t rgb, int shade) {
  const float f = std::clamp(0.3f + 0.7f * static_cast<float>(shade) / 64, 0.35f, 1.9f);
  std::uint32_t o = 0xFF000000;
  for (int s = 0; s < 24; s += 8) {
    const float v = static_cast<float>(rgb >> s & 255);
    o |= static_cast<std::uint32_t>((f <= 1 ? v * f : v + (255 - v) * (f - 1) * 0.45f) + 0.5f) << s;
  }
  return o;
}

namespace {

// The layers of some art as outlines that start at (x0, y0), `scale` to one of its units.
std::vector<clip::Shape> shapesOf(std::span<const ArtLayer> layers, std::span<const std::uint16_t> rings,
                                  std::span<const std::int16_t> points, double xScale, double yScale, double x0, double y0) {
  std::vector<clip::Shape> o;
  std::size_t ring = 0, point = 0;
  for (const ArtLayer& l : layers) {
    clip::Shape& s = o.emplace_back();
    for (std::uint32_t i = 0; i < l.rings; ++i, ++ring) {
      clip::Ring& r = s.emplace_back();
      for (int n = 0; n < rings[ring]; ++n, point += 2)
        r.push_back({x0 + points[point] * xScale, y0 + points[point + 1] * yScale});
    }
  }
  return o;
}

// The wrap on one piece of the gun, in eighths of a pixel: layer(argb), then ring(outline) for each.
template <class Layer, class Ring>
void wrapPiece(const WrapPlace& place, const Wrapping& wrapping, Layer&& layer, Ring&& ring) {
  const Wrap& wrap = *wrapping.wrap;
  const auto own = shapesOf(place.layers, place.rings, place.points, 1, 1, 0, 0);
  const clip::Region region(own[0]);
  const auto draw = [&](std::uint32_t argb, const clip::Shape& s) {
    if (s.empty()) return;
    layer(argb);
    for (const clip::Ring& r : s) ring(r);
  };
  const bool clear = wrap.layers[0].argb == 0;  // the gun shows through it
  if (!clear) draw(wrap.layers[0].argb, own[0]);
  // Seen from this side the pattern runs backwards. Where it starts was measured on photos of two
  // guns in the game; the odd bits keep its corners off the corners of the piece.
  constexpr double kFromX = 0.0251937, kFromY = 0.1851713, kUnit = 4096;
  const double tile = wrapping.tile * 8, x0 = place.x - kFromX * tile, y0 = place.y - kFromY * tile;
  const auto box = region.box();
  const int i0 = static_cast<int>(std::floor((x0 - box.x1) / tile)), i1 = static_cast<int>(std::floor((x0 - box.x0) / tile)),
            j0 = static_cast<int>(std::floor((box.y0 - y0) / tile)), j1 = static_cast<int>(std::floor((box.y1 - y0) / tile));
  auto pattern = shapesOf(wrap.layers, wrap.rings, wrap.points, -tile / kUnit, tile / kUnit, 0, 0);
  // Tiles reach a little into the next ones, or a fine line could show between them. Neighbours are
  // never in the same layer, so that they do not cancel each other out.
  if (!clear)
    for (clip::Shape& s : pattern)
      for (clip::Ring& r : s)
        for (clip::Point& p : r)
          for (double* v : {&p.x, &p.y}) {
            const double end = v == &p.x ? -tile : tile;
            if (*v == 0) *v = end < 0 ? 2.1 : -2.1;
            else if (std::abs(*v - end) < 1e-6) *v += end < 0 ? -2.1 : 2.1;
          }
  for (std::size_t k = 1; k < pattern.size(); ++k)
    for (int group = 0; group < 4; ++group) {
      clip::Shape here;
      for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i)
          if ((i & 1) + 2 * (j & 1) == group) region.cut(pattern[k], x0 - i * tile, y0 + j * tile, here);
      draw(wrap.layers[k].argb, here);
    }
  if (!clear)
    for (std::size_t k = 1; k < own.size(); ++k) draw(place.layers[k].argb, own[k]);
}

}  // namespace

Drawing drawParts(std::span<const PartArt* const> parts, const Placing& at,
                  std::span<const std::uint32_t> unseen, const GunPaint& paint, const Wrapping& wrap) {
  std::vector<const PartArt*> sorted(parts.begin(), parts.end());
  std::ranges::stable_sort(sorted, {}, &PartArt::order);
  const float kx = at.xScale / 8, ky = at.yScale / 8;
  // Mirrored outlines are drawn backwards, so that holes and outlines run the same ways as ever.
  const bool backwards = kx * ky < 0;
  ShapePainter p;
  // The more areas are painted, the fewer shades each can have: one drawing has few colours.
  const int step = 2 + 2 * static_cast<int>(paint.size() - std::ranges::count(paint, 0u)) + (wrap.wrap ? 2 : 0);
  const auto colour = [&](const ArtLayer& l) {
    if (!l.area || !paint[l.area - 1]) return l.argb;
    return painted(paint[l.area - 1], 64 + (l.shade - 64) / step * step);
  };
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
      if (wanted) p.fillLayer(colour(l), kMaxFills);
      for (std::uint32_t i = 0; i < l.rings; ++i, ++ring)
        for (int n = 0, all = a.rings[ring]; n < all; ++n, point += 2) {
          if (!wanted) continue;
          const std::size_t from = backwards ? point + 2 * (all - 1 - 2 * n) : point;
          const float x = (a.points[from] + dx) * kx + at.x0,
                      y = (a.points[from + 1] + dy) * ky + at.y0;
          n ? p.line(x, y) : p.move(x, y);
        }
    }
    if (rim || !wrap.wrap || !a.wrap) return;
    wrapPiece(*a.wrap, wrap, [&](std::uint32_t argb) { p.fillLayer(argb, kMaxFills); },
              [&](const clip::Ring& r) {
                for (std::size_t n = 0, all = r.size(); n < all; ++n) {
                  const clip::Point& q = r[backwards ? all - 1 - n : n];
                  const float x = (static_cast<float>(q.x) + dx) * kx + at.x0, y = (static_cast<float>(q.y) + dy) * ky + at.y0;
                  n ? p.line(x, y) : p.move(x, y);
                }
              });
  };
  // First of all, so that the colours of the game are there however many others follow.
  for (std::uint32_t c : paint)
    if (c) p.fillLayer(c, kMaxFills);
  if (wrap.wrap) {
    for (const ArtLayer& l : wrap.wrap->layers)
      if (l.argb) p.fillLayer(l.argb, kMaxFills);
    for (const PartArt* a : sorted)
      if (a->wrap && wrap.wrap->layers[0].argb)
        for (const ArtLayer& l : a->wrap->layers.subspan(1)) p.fillLayer(l.argb, kMaxFills);
  }
  for (const PartArt* a : sorted) draw(*a, true);
  for (const PartArt* a : sorted) draw(*a, false);
  return p.finish();
}

Drawing drawParts(std::span<const PartArt* const> parts, float scale,
                  std::span<const std::uint32_t> unseen, const GunPaint& paint, const Wrapping& wrap) {
  return drawParts(parts, Placing{scale, scale}, unseen, paint, wrap);
}

Drawing drawFitted(const FittedArt& art, float scale) {
  return drawParts(art.parts, scale, art.painted ? art.unique->kit : std::span<const std::uint32_t>{},
                   art.paint, art.wrap);
}

Drawing drawOnWheel(const GunArt& gun, const FittedArt& art, float scale) {
  const WheelPicture& w = gun.wheel;
  const Placing at{-w.scale * scale, w.scale * scale, (w.scale * GunArt::width + w.x0) * scale,
                   w.y0 * scale};
  if (!art.painted) return drawParts(art.parts, at, {}, art.paint, art.wrap);
  std::vector<const PartArt*> parts = art.parts;
  std::ranges::replace(parts, &art.unique->art, &art.unique->wheelArt);
  return drawParts(parts, at, art.unique->kit);
}

FittedArt wholeArt(const GunArt& gun, FittedArt art) {
  if (art.whole || art.parts.empty()) return art;
  std::uint32_t removed = 0;
  std::vector<std::uint32_t> as;
  for (const PartArt* p : art.parts)
    if (const Fit* f = fitOf(gun, p->part)) removed |= f->removes, as.push_back(f->as);
  art.parts.clear();
  for (std::size_t i = 0; i < gun.pieces.size(); ++i)
    if (gun.plain[i] >= 0 ? !(removed >> gun.plain[i] & 1) : has(as, gun.pieces[i].part))
      art.parts.push_back(&gun.pieces[i]);
  art.whole = true;
  return art;
}

Drawing drawInBox(const GunArt& gun, const FittedArt& art, float width, float height) {
  std::vector<const PartArt*> parts = art.parts;
  if (art.painted) std::ranges::replace(parts, &art.unique->art, &art.unique->wheelArt);
  const auto unseen = art.painted ? art.unique->kit : std::span<const std::uint32_t>{};
  // Everything in the units of WheelRoom, mirrored, first with the middle still unknown.
  const float unit = height / WheelRoom::pictureHeight;
  const float k = gun.wheel.scale * width / gun.wheel.width / unit / 8;
  const auto each = [&](auto&& edge) {
    for (const PartArt* a : parts) {
      int dx = 0, dy = 0;
      for (const PartMove& m : a->moves)
        if (m.dx != PartMove::kRule &&
            (has(unseen, m.with) || std::ranges::find(parts, m.with, &PartArt::part) != parts.end()))
          dx += m.dx, dy += m.dy;
      std::size_t point = 0;
      for (const std::uint16_t n : a->rings) {
        for (std::size_t i = 0; i < n; ++i) {
          const std::size_t p = point + 2 * i, q = point + 2 * ((i + 1) % n);
          edge(-k * (a->points[p] + dx), k * (a->points[p + 1] + dy), -k * (a->points[q] + dx),
               k * (a->points[q + 1] + dy));
        }
        point += 2 * std::size_t{n};
      }
    }
  };
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  each([&](float x, float y, float, float) {
    x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
  });
  if (x1 <= x0 || y1 <= y0) return {};
  const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  float s = std::min({1.0f, 2 * WheelRoom::halfWidth / (x1 - x0), 2 * WheelRoom::halfHeight / (y1 - y0)});
  // Each point has to stay left of the badges or under them; long edges are looked at in between too.
  each([&](float ax, float ay, float bx, float by) {
    const int steps = 1 + static_cast<int>(std::max(std::abs(bx - ax), std::abs(by - ay)) / 2);
    for (int i = 0; i < steps; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(steps);
      const float x = ax + (bx - ax) * t - cx, y = ay + (by - ay) * t - cy;
      if (x * s > WheelRoom::badgesX && -y * s > WheelRoom::badgesY)
        s = std::max(WheelRoom::badgesX / x, WheelRoom::badgesY / -y);
    }
  });
  const float scale = 8 * k * s * unit;
  return drawParts(parts, Placing{-scale, scale, width / 2 - cx * s * unit, height / 2 - cy * s * unit}, unseen,
                   art.paint, art.wrap);
}
