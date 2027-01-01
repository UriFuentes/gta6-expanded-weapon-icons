#pragma once
#include <array>
#include <cstdint>

// GTA VI Series X 1.0.2.1. RVAs relative to the image base. Every function was read in a
// decompile of this build. The probe patches no code: it replaces class table entries.
namespace rva {

using Bytes16 = std::array<std::uint8_t, 16>;
struct Fn {
  std::uint32_t rva;
  Bytes16 bytes;  // expected at the entry
};

// Called, all of them only to read.
inline constexpr Fn kPlayerInventory{0x02EDE700, {0x48, 0x8B, 0x05, 0x31, 0x87, 0xC7, 0x07, 0x48,
                                                  0x85, 0xC0, 0x74, 0x0B, 0x8B, 0x88, 0x9C, 0x00}};
// (container map, container id): its items, or null.
inline constexpr Fn kChildrenOf{0x05416470, {0x48, 0x83, 0x3A, 0x00, 0x74, 0x18, 0x48, 0x83,
                                             0x7A, 0x08, 0x00, 0x49, 0x89, 0xD0, 0x74, 0x0E}};
// (ped id): the ped's weapons.
inline constexpr Fn kPedWeapons{0x04F3A1D0, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D,
                                             0x00, 0x00, 0x06, 0x00, 0x75, 0x3A, 0x81, 0xE1}};
// (weapons + 0x1410, hand): the selected weapon's entry, or null.
inline constexpr Fn kSelected{0x00C17400, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00,
                                           0x00, 0x48, 0x85, 0xC0, 0x75, 0x07, 0x31, 0xC0}};
// (ped id, hand): pointer to the handle of the object held there.
inline constexpr Fn kHeldObject{0x051E7160, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x89, 0xD6, 0xE8,
                                             0xB4, 0xA3, 0xEF, 0xFF, 0x48, 0x89, 0xC1, 0x89}};
// (object id): the weapon part of an object, or null.
inline constexpr Fn kWeaponOfObject{0x04EAA5A0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00,
                                                 0x00, 0x48, 0x85, 0xC0, 0x74, 0x09, 0x48, 0x8B}};
// (text table id, label, 0): the words, or null.
inline constexpr Fn kWords{0x0375D280, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x45,
                                        0x31, 0xC9, 0x31, 0xF6, 0xE8, 0x3F, 0xAE, 0xFF}};
inline constexpr std::array kAll{kPlayerInventory, kChildrenOf,     kPedWeapons, kSelected,
                                 kHeldObject,      kWeaponOfObject, kWords};

// For ExpandedWeaponIcons, which adds a shape of its own beside the game's picture of the gun. The same
// functions as in Stash Breakdown.
inline constexpr Fn kSetVisible{0x00B844A0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x38, 0x91, 0x54,
                                             0x01, 0x00, 0x00, 0x75, 0x06, 0x48, 0x83, 0xC4}};
inline constexpr Fn kInvalidateLayout{0x00CDCEB0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE,
                                                   0x48, 0x8B, 0x49, 0x70, 0xBA, 0x00, 0x0A, 0x00}};
inline constexpr Fn kNewShape{0x00FDE7D0, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xB9, 0x78, 0x01,
                                           0x00, 0x00, 0xBA, 0x08, 0x00, 0x00, 0x00, 0xE8}};
inline constexpr Fn kInsertChild{0x01998580, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                              0x48, 0x83, 0xEC, 0x48, 0x44, 0x89, 0xC3, 0x44}};
inline constexpr Fn kMarkDirty{0x0076C100, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B,
                                            0x81, 0x4C, 0x01, 0x00, 0x00, 0x48, 0x89, 0xCE}};
inline constexpr Fn kHeapEnter{0x04FC9930, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B,
                                            0x05, 0xEF, 0xF1, 0xE3, 0x01, 0x65, 0x4C, 0x8B}};
inline constexpr Fn kHeapLeave{0x04FD9D80, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x05, 0xA1,
                                            0xED, 0xE2, 0x01, 0x65, 0x48, 0x8B, 0x14, 0x25}};
inline constexpr Fn kHeapAlloc{0x04D9C140, {0x48, 0x89, 0xC8, 0x48, 0x89, 0xD1, 0x48, 0x89,
                                            0xC2, 0xE9, 0x12, 0x00, 0x00, 0x00, 0xCC, 0xCC}};
inline constexpr Fn kWidgetRender{0x00591980, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x81,
                                               0x4C, 0x01, 0x00, 0x00, 0x48, 0x89, 0xD6, 0x48}};
inline constexpr Fn kShapeRender{0x016D59F0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89,
                                              0xD6, 0x48, 0x89, 0xCF, 0xE8, 0x7F, 0xBF, 0xEB}};
inline constexpr Fn kNodeValid{0x0530D6F0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89,
                                            0xCE, 0x48, 0x8B, 0x49, 0x08, 0x48, 0x8D, 0x54}};
inline constexpr Fn kReserveBytes{0x05EA8AE0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x39,
                                               0x51, 0x10, 0x74, 0x32, 0x48, 0x89, 0xD7, 0x48}};
inline constexpr Fn kGrowFills{0x0025EA80, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48,
                                            0x83, 0xEC, 0x30, 0x4C, 0x8B, 0x71, 0x08, 0x4C}};
inline constexpr Fn kGrowStrokes{0x016D6920, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48,
                                              0x8B, 0x41, 0x08, 0x4C, 0x29, 0xC0, 0x77, 0x7B}};
inline constexpr Fn kSetNodePath{0x00598D50, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48,
                                              0x89, 0xD7, 0x48, 0x89, 0xCE, 0xE8, 0x8E, 0x49}};
inline constexpr std::array kDrawing{
    kSetVisible, kInvalidateLayout, kNewShape,     kInsertChild, kMarkDirty,
    kHeapEnter,  kHeapLeave,        kHeapAlloc,    kWidgetRender, kShapeRender,
    kNodeValid,  kReserveBytes,     kGrowFills,    kGrowStrokes, kSetNodePath};
inline constexpr std::uint32_t kShapeAllocator = 0x0ABCC310;  // ptr; virtual at +0x50 allocates
inline constexpr std::uint32_t kShapeVtable = 0x061A7660;
inline constexpr std::uint32_t kPathVtable = 0x0663EF50;
inline constexpr std::uint32_t kPanelVtable = 0x06310470;  // children share the whole area
inline constexpr std::uint32_t kImageVtable = 0x0619DBA0;

// Class table entries the probe replaces, and what the game has in them. Stash Breakdown puts
// its own function in the first one, so whatever is there is called afterwards.
struct Entry {
  std::uint32_t at;
  std::uint32_t original;
};
inline constexpr Entry kMinimapTick{0x0619EC68, 0x00B83EC0};  // every frame, on the UI thread
inline constexpr std::uint32_t kRenderSlot = 0xF8;            // a widget is about to be redrawn
inline constexpr Entry kPanelRender{0x06310470 + kRenderSlot, 0x00591980};
inline constexpr Entry kControlRender{0x063100A0 + kRenderSlot, 0x00591980};
inline constexpr Entry kImageRender{0x0619DBA0 + kRenderSlot, 0x022CAA20};
inline constexpr Entry kPanelLayout{0x06310470 + 0x138, 0x00B456A0};
// The wheel has a per-frame function of its own, but the game only calls it while a short timer runs.
inline constexpr Entry kWheelTick{0x063108E8, 0x058C2540};
inline constexpr std::uint32_t kWheelVtable = 0x06310820;
inline constexpr std::array kEntries{kWheelTick, kMinimapTick, kPanelRender, kControlRender, kImageRender};

inline constexpr std::uint32_t kTextVtable = 0x061A2C90;
inline constexpr std::uint32_t kPagedTextVtable = 0x061A38E0;

// Data.
inline constexpr std::uint32_t kPlayerPed = 0x0AB56E38;   // ptr
inline constexpr std::uint32_t kObjectPool = 0x0ABBE2E8;  // ptr

}  // namespace rva

namespace widget {
inline constexpr std::uint32_t kMargins = 0x30;    // float left, top, right, bottom
inline constexpr std::uint32_t kFixedSize = 0x48;  // float w, h; used where the mode is 0
inline constexpr std::uint32_t kSizeModes = 0x58;  // u32 for w, h: 0 fixed, 2 to fit
inline constexpr std::uint32_t kHAlign = 0x60;     // u32, 0 = start; the vertical one follows
inline constexpr std::uint32_t kParent = 0x70;
inline constexpr std::uint32_t kPosition = 0xB0;  // float x, y inside the parent
inline constexpr std::uint32_t kSize = 0x118;     // float w, h
inline constexpr std::uint32_t kNameHash = 0x134;
inline constexpr std::uint32_t kDirty = 0x14C;  // u32
inline constexpr std::uint32_t kDirtyColour = 0x10;
inline constexpr std::uint32_t kDirtyShape = 0x200;
inline constexpr std::uint32_t kShown = 0x155;  // visible, and so are its parents
inline constexpr std::uint32_t kOpacity = 0x157;  // i8 percent, below 0 = from the style
inline constexpr std::uint32_t kContent = 0x158;  // controls keep their one child from here on
inline constexpr std::uint32_t kChildCapacity = 0x168;
inline constexpr std::uint32_t kChildCount = 0x16C;
inline constexpr std::uint32_t kChildren = 0x170;
inline constexpr std::uint32_t kString = 0x190;  // texts: char*
inline constexpr std::uint32_t kLabel = 0x198;   // texts: name hash; used without a string
inline constexpr std::uint32_t kPicture = 0x198;  // images: u64, the texture's name
inline constexpr std::uint32_t kEnd = 0x1C0;     // what the image class takes up
}  // namespace widget

// Names in the HUD from the probe's snapshots: the picture of the gun in hand and what it is in,
// innermost first. The panel around the picture is 384x96, exactly as large as the picture.
namespace hud {
inline constexpr std::array<std::uint32_t, 4> kGunPicture{0xFDFA48E7, 0x7EF48C91, 0xF0EB7183,
                                                          0x8EB61EEF};
}  // namespace hud

// And on the weapon wheel: the picture of a gun, the panel it is in with the ammunition, its sector
// of the wheel, the wheel. The sectors have a name each.
namespace wheel {
inline constexpr std::uint32_t kGunPicture = 0xFDFA48E7, kPanel = 0x9B7884F6, kWheel = 0x4A831F7B;
}  // namespace wheel

namespace inventory {
inline constexpr std::uint32_t kMap = 0x10;    // ptr to the container map
inline constexpr std::uint32_t kRoots = 0x70;  // 13 item ptrs
inline constexpr std::uint32_t kRootCount = 13;
inline constexpr std::uint32_t kMapRoot = 0x70;  // in the map: one more root item
inline constexpr std::uint32_t kOwner = 0x08;     // u32, whose it is
inline constexpr std::uint32_t kGunCount = 0x3B4;  // u32
inline constexpr std::uint32_t kGuns = 0x3B8;      // ptr to that many item ptrs
inline constexpr std::uint32_t kOwnedWeapons = 0x7A78C04D;  // "slotid_owned_weapons_0"
}  // namespace inventory

namespace item {
inline constexpr std::uint32_t kId = 0x20;    // two u64
inline constexpr std::uint32_t kParent = 0x30;  // ptr
inline constexpr std::uint32_t kInfo = 0x38;  // ptr
inline constexpr std::uint32_t kSlot = 0x40;  // name hash
inline constexpr std::uint32_t kMarks = 0x44;  // u8
inline constexpr std::uint8_t kFitted = 1;     // of a part: it is the one on the gun
inline constexpr std::uint32_t kWith = 0x5C;   // guns: u32, whose inventory it is with
}  // namespace item

namespace item_info {
inline constexpr std::uint32_t kName = 0x08;      // name hash
inline constexpr std::uint32_t kCategory = 0x10;  // name hash
}  // namespace item_info

namespace category {
inline constexpr std::uint32_t kWeapon = 0xE68A4A98;  // "weapon"
inline constexpr std::uint32_t kAmmo = 0x125B4637;    // "ammo"
}  // namespace category

// A weapon's entry among the ped's weapons, or a part fitted to a weapon object.
namespace entry {
inline constexpr std::uint32_t kName = 0x20;    // name hash
inline constexpr std::uint32_t kInfo = 0x28;    // ptr
inline constexpr std::uint32_t kText = 0x10;    // in that: ptr
inline constexpr std::uint32_t kLabel = 0x4C;   // in that: name hash of the label
}  // namespace entry

namespace held {
inline constexpr std::uint32_t kPedId = 0x9C;        // also on objects
inline constexpr std::uint32_t kSelection = 0x1410;  // in the ped's weapons
// From the selection on: the id of the gun in the right hand, and the places on the body a gun can
// be in, as an index for each into a list of ptrs.
inline constexpr std::uint32_t kSelectedId = 0xB8;   // two u64
inline constexpr std::uint32_t kPlaces = 0x78;       // ptr
inline constexpr std::uint32_t kPlaceIndex = 0x88;   // u8 each, 0xFF = nothing there
inline constexpr std::uint32_t kPlaceCount = 18;
inline constexpr std::uint32_t kPlaceId = 0x08;      // in a place: two u64
inline constexpr std::uint32_t kHandle = 0x18;       // u32
inline constexpr std::uint32_t kNoHandle = 0x1FFFF;
inline constexpr std::uint32_t kPoolObjects = 0x00;  // ptr
inline constexpr std::uint32_t kPoolStride = 0x08;   // u32
inline constexpr std::uint32_t kPoolStates = 0x28;   // ptr to one u32 per object
inline constexpr std::uint32_t kPoolMask = 0x30;     // u32
inline constexpr std::uint32_t kPartCount = 0x44;    // on the weapon object
inline constexpr std::uint32_t kParts = 0x48;        // that many entry ptrs, in place
}  // namespace held
