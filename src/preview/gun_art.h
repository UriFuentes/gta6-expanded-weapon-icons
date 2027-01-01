#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/shape_path.h"

// One colour of a drawing: that many closed outlines, holes running the other way.
struct ArtLayer {
  std::uint32_t argb;
  std::uint32_t rings;
};
// Another fitted part that carries this one along, in eighths of a pixel.
struct PartMove {
  std::uint32_t with;
  std::int16_t dx, dy;
};
// A part drawn onto the game's picture of a gun, in eighths of a pixel of that picture. It may
// reach past the picture's edges.
struct PartArt {
  std::uint32_t part;  // the game's number for it
  const char* name;
  std::uint32_t order;  // higher ones lie over lower ones
  std::uint32_t under;  // that many layers, the black rim, belong under every other part
  std::span<const ArtLayer> layers;
  std::span<const std::uint16_t> rings;  // points in each
  std::span<const std::int16_t> points;  // x, y
  std::span<const PartMove> moves;
};
// What fitting a part does to the pieces of the gun.
struct Fit {
  std::uint32_t part;
  std::uint32_t as;       // the part whose pieces stand for it, mostly itself
  const char* name;
  std::uint32_t removes;  // one bit for each piece of the plain gun
  bool replaces;          // the game's picture is wrong with it
};
// A unique gun: the whole of it in its own paint, with the parts it comes with.
struct GunArt;
struct PaintedGun {
  const GunArt* gun;  // what it is when not painted
  PartArt art;
  std::span<const std::uint32_t> key;    // all of these fitted: it is this gun
  std::span<const std::uint32_t> kit;    // the parts it comes with
  std::span<const std::uint32_t> cover;  // wraps and frame colours: another one hides its paint
};
struct GunArt {
  std::uint32_t weapon;
  const char* name;
  std::uint64_t hudPicture;
  std::span<const PartArt> parts;     // to go on top of the game's picture
  // The whole gun in pieces, for when the game's picture is wrong. Those of the plain gun have a
  // number in `plain`, the others are -1 there and belong to PartArt::part.
  std::span<const PartArt> pieces;
  std::span<const std::int32_t> plain;
  std::span<const Fit> fits;
  // Every HUD picture of a gun is this large.
  static constexpr float width = 512, height = 128;
};

// Takes the file made by tools/art/pack/pack.py; the bytes have to stay. False if it is damaged.
bool loadGunArt(std::span<const std::byte> file);
std::span<const GunArt> allGunArt();
// The gun with this HUD picture, or null.
const GunArt* gunWithPicture(std::uint64_t picture);
// The unique guns; none in the version without their paint.
std::span<const PaintedGun> allPaintedGuns();
// What to draw for a gun with these parts fitted. `whole`: instead of the game's picture, not on
// top of it. A unique gun is drawn in its own paint as long as all visible parts it came with are
// on it; parts added to it go on top.
struct FittedArt {
  bool whole = false;
  const PaintedGun* unique = nullptr;  // which one it is, also when its paint cannot be used
  bool painted = false;
  std::vector<const PartArt*> parts;
  bool operator==(const FittedArt&) const = default;
};
FittedArt fittedArt(const GunArt& gun, std::span<const std::uint32_t> fitted);
// The drawing of these parts together, lowest first, `scale` UI units to a pixel of the picture.
// `unseen`: parts that are on the gun without being drawn here, but may carry others along.
Drawing drawParts(std::span<const PartArt* const> parts, float scale,
                  std::span<const std::uint32_t> unseen = {});
// The same for what fittedArt() gave.
Drawing drawFitted(const FittedArt& art, float scale);
