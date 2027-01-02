#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/shape_path.h"

// One colour of a drawing: that many closed outlines, holes running the other way.
struct ArtLayer {
  std::uint32_t argb;
  std::uint16_t rings;
  std::uint8_t area;   // of the game's paint areas, from 1 on; 0: no paint goes there
  std::uint8_t shade;  // how light it is there, in 64ths of what most of that part is
};
// The colour in each of the game's paint areas, 0 where none is fitted: metal frame, secondary parts,
// minor parts, mechanism, polymer frame, polymer furniture, wood.
using GunPaint = std::array<std::uint32_t, 7>;
// A colour, plating or wood finish of the game's shop, or a wrap.
struct Paint {
  static constexpr std::uint32_t kWrap = 8, kFinish = 0x100;
  std::uint32_t number;  // the game's for it
  std::uint32_t rgb;
  std::uint32_t area;  // its place in GunPaint; with kFinish a colour on the same area goes over it
  const char* name;
};
// Another fitted part that carries this one along, in eighths of a pixel.
// With dx == kRule it is no move but a rule about showing this one: dy == 0 hides it while `with`
// is fitted, otherwise it shows only while one of the parts with such a rule is fitted.
struct PartMove {
  static constexpr std::int16_t kRule = -32768;
  std::uint32_t with;
  std::int16_t dx, dy;
};
// A wrap of the game's shop: a pattern that repeats in both directions. Its points are in 4096ths of
// the tile. The first layer is the whole tile, without a colour if the gun shows through the wrap.
struct Wrap {
  std::uint32_t number;  // the game's for it
  const char* name;
  float per;  // how many times it repeats where the usual one does once
  std::span<const ArtLayer> layers;
  std::span<const std::uint16_t> rings;
  std::span<const std::int16_t> points;
};
// Where a wrap goes on a piece of a gun, in eighths of a pixel like the piece. The first layer is the
// place itself, the others are see-through and give the wrap the shading of the piece.
struct WrapPlace {
  float x, y;  // the middle of the part, from where the pattern is laid out
  std::span<const ArtLayer> layers;
  std::span<const std::uint16_t> rings;
  std::span<const std::int16_t> points;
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
  const WrapPlace* wrap = nullptr;  // null where none goes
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
  PartArt wheelArt;  // the same with lettering that reads right on the wheel, where it is mirrored
  std::span<const std::uint32_t> key;    // all of these fitted: it is this gun
  std::span<const std::uint32_t> kit;    // the parts it comes with
  std::span<const std::uint32_t> cover;  // wraps and frame colours: another one hides its paint
};
// The picture of a gun on the weapon wheel. It shows the gun from the other side: a point (x, y) of
// the HUD picture is at (scale * (512 - x) + x0, scale * y + y0) there.
struct WheelPicture {
  std::uint64_t picture;
  float scale, x0, y0;
  float width;
  static constexpr float height = 256;
};
struct GunArt {
  std::uint32_t weapon;
  const char* name;
  std::uint64_t hudPicture;
  std::uint32_t item;  // the name such a gun has in the inventory
  WheelPicture wheel;
  std::span<const PartArt> parts;     // to go on top of the game's picture
  // The whole gun in pieces, for when the game's picture is wrong. Those of the plain gun have a
  // number in `plain`, the others are -1 there and belong to PartArt::part.
  std::span<const PartArt> pieces;
  std::span<const std::int32_t> plain;
  std::span<const Fit> fits;
  float tile;  // pixels of the HUD picture that the usual wrap takes to repeat
  // Every HUD picture of a gun is this large.
  static constexpr float width = 512, height = 128;
};

// Takes the file made by tools/art/pack/pack.py; the bytes have to stay. False if it is damaged.
bool loadGunArt(std::span<const std::byte> file);
std::span<const GunArt> allGunArt();
// The gun with this HUD picture, or null.
const GunArt* gunWithPicture(std::uint64_t picture);
// The gun with this picture on the weapon wheel, or null.
const GunArt* gunWithWheelPicture(std::uint64_t picture);
// The unique guns; none in the version without their paint.
std::span<const PaintedGun> allPaintedGuns();
// One of the game's sets of parts. A gun that came as one, as every unique gun does, has only the
// number of the set fitted to it in the inventory; the gun in hand has the parts themselves.
struct Kit {
  std::uint32_t number;
  std::span<const std::uint32_t> parts;
};
std::span<const Kit> allKits();
std::span<const Paint> allPaints();
std::span<const Wrap> allWraps();
// The same parts, with those of a set in place of its number.
std::vector<std::uint32_t> withoutKits(std::span<const std::uint32_t> fitted);
// What to draw for a gun with these parts fitted. `whole`: instead of the game's picture, not on
// top of it. A unique gun is drawn in its own paint as long as all visible parts it came with are
// on it; parts added to it go on top. Paint needs the whole gun: the game's picture never has it.
// A wrap goes over the paint, on the parts that take one.
struct Wrapping {
  const Wrap* wrap = nullptr;
  float tile = 0;  // pixels of the HUD picture until it repeats
  bool operator==(const Wrapping&) const = default;
};
struct FittedArt {
  bool whole = false;
  const PaintedGun* unique = nullptr;  // which one it is, also when its paint cannot be used
  bool painted = false;
  std::vector<const PartArt*> parts;
  GunPaint paint{};  // only what shows on these parts; a unique gun in its own paint has none
  Wrapping wrap{};   // the same for this
  bool operator==(const FittedArt&) const = default;
};
FittedArt fittedArt(const GunArt& gun, std::span<const std::uint32_t> fitted);
// Where a pixel of the HUD picture goes, in UI units.
struct Placing {
  float xScale, yScale, x0 = 0, y0 = 0;
};
// How a shape of that shade looks in a colour: 64 is exactly the colour of the game.
std::uint32_t painted(std::uint32_t rgb, int shade);
// The drawing of these parts together, lowest first, `scale` UI units to a pixel of the picture.
// `unseen`: parts that are on the gun without being drawn here, but may carry others along.
Drawing drawParts(std::span<const PartArt* const> parts, const Placing& at,
                  std::span<const std::uint32_t> unseen = {}, const GunPaint& paint = {},
                  const Wrapping& wrap = {});
Drawing drawParts(std::span<const PartArt* const> parts, float scale,
                  std::span<const std::uint32_t> unseen = {}, const GunPaint& paint = {},
                  const Wrapping& wrap = {});
// The same for what fittedArt() gave.
Drawing drawFitted(const FittedArt& art, float scale);
// And for the gun's picture on the wheel, `scale` UI units to a pixel of that.
Drawing drawOnWheel(const GunArt& gun, const FittedArt& art, float scale);
// The same as a whole gun, also where the parts could go on top of the game's picture: that one
// cannot be moved. Nothing stays nothing.
FittedArt wholeArt(const GunArt& gun, FittedArt art);
// What is free around the middle of a gun's picture in its box on the wheel, in UI units while the
// picture is 164 high: the box is 380 wide, the ammunition starts 80 under the middle, and the badges
// of the parts that can be switched are in the upper right corner.
struct WheelRoom {
  static constexpr float pictureHeight = 164, halfWidth = 176, halfHeight = 74, badgesX = 68, badgesY = 34;
};
// A whole gun in the middle of its picture on the wheel, `width` x `height` UI units, made smaller
// if it does not fit into the free room.
Drawing drawInBox(const GunArt& gun, const FittedArt& art, float width, float height);
