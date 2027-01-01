#include "preview/paint.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

#include "game/addresses.h"
#include "game/safe_mem.h"
#ifndef _WIN32
#include "native/host.h"
#endif

namespace {

constexpr std::size_t kSlots = 76;  // past the last entry of the class
constexpr std::size_t kRenderSlot = 31;

PaintFns gFns{};
// One entry of type information sits in front.
using Table = std::array<std::uintptr_t, kSlots + 1>;
Table gShapeTable{};
struct Shape {
  std::shared_ptr<const Drawing> drawing;
  std::uint32_t repaints = 0;
};
std::mutex gShapesMutex;
std::map<std::uintptr_t, Shape> gShapes;

// The game's growable array.
struct Vec {
  std::uint8_t* data;
  std::uint64_t size;
  std::uint64_t capacity;
};

struct GameFill {
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
};
struct GameStroke {
  float width;
  float unit;
  std::uint32_t capsAndJoins;  // 0 = round
  float miter;
  std::uint32_t argb;
  std::uint32_t pad;
  void* gradient;
  void* dashes;
};
struct GamePath {
  std::uintptr_t vtable;
  std::int32_t refs;
  std::uint32_t pad0;
  std::uint32_t state;  // 5 = path closed
  std::uint32_t pad1;
  Vec fills;
  Vec strokes;
  Vec* commands;
  std::uint32_t pad2;
  float start[2];
  float last[2];
  std::uint32_t pad3;
  Vec commandStorage;
};
static_assert(sizeof(GameFill) == 0x10 && sizeof(GameStroke) == 0x28 && sizeof(GamePath) == 0x80);
static_assert(offsetof(GamePath, fills) == 0x18 && offsetof(GamePath, strokes) == 0x30 &&
              offsetof(GamePath, commands) == 0x48 && offsetof(GamePath, commandStorage) == 0x68);

void paintShape(void* widget, void* node) {
  const auto* w = static_cast<const std::uint8_t*>(widget);
  std::uint32_t dirty = 0;
  std::memcpy(&dirty, w + widget::kDirty, sizeof dirty);
  if (w[widget::kShown] != 1 || !(dirty & widget::kDirtyShape) || !gFns.nodeValid(node)) return;
  std::shared_ptr<const Drawing> drawing;
  {
    std::lock_guard lock(gShapesMutex);
    const auto s = gShapes.find(reinterpret_cast<std::uintptr_t>(widget));
    if (s != gShapes.end()) drawing = s->second.drawing;
  }
  void* path = drawing ? makeGamePath(*drawing) : nullptr;
  if (!path) return;
  gFns.setNodePath(node, nullptr);
  gFns.setNodePath(node, path);
  std::lock_guard lock(gShapesMutex);
  const auto s = gShapes.find(reinterpret_cast<std::uintptr_t>(widget));
  if (s != gShapes.end()) ++s->second.repaints;
}

void GAMEAPI renderShape(void* widget, void* node) {
  gFns.widgetRender(widget, node);
#ifdef _WIN32
  paintShape(widget, node);
#else
  host::during([&] { paintShape(widget, node); });
#endif
}

bool copyTable(Table& to, std::uintptr_t from, std::uintptr_t expectedRender, void* render) {
  if (!safeCopy(to.data(), reinterpret_cast<const void*>(from - 8), sizeof to) ||
      to[1 + kRenderSlot] != expectedRender)
    return false;
  to[1 + kRenderSlot] = reinterpret_cast<std::uintptr_t>(render);
  return true;
}

}  // namespace

bool paintInit(const PaintFns& fns, std::uintptr_t shapeVtable, std::uintptr_t shapeRender) {
  gFns = fns;
  return copyTable(gShapeTable, shapeVtable, shapeRender, reinterpret_cast<void*>(&renderShape));
}

bool paintAdoptShape(std::uintptr_t widget) {
  {
    std::lock_guard lock(gShapesMutex);
    gShapes[widget] = {};  // also when an old one was at the same address
  }
  return writeAt(widget, reinterpret_cast<std::uintptr_t>(gShapeTable.data() + 1));
}

void paintSet(std::uintptr_t widget, Drawing drawing) {
  auto d = std::make_shared<const Drawing>(std::move(drawing));
  std::lock_guard lock(gShapesMutex);
  gShapes[widget].drawing = std::move(d);
}

std::uint32_t paintCount(std::uintptr_t widget) {
  std::lock_guard lock(gShapesMutex);
  const auto s = gShapes.find(widget);
  return s == gShapes.end() ? 0 : s->second.repaints;
}

void paintForget(std::uintptr_t widget) {
  std::lock_guard lock(gShapesMutex);
  gShapes.erase(widget);
}

void* makeGamePath(const Drawing& d) {
  std::uintptr_t allocator = 0, vtable = 0, alloc = 0;
  if (d.bytes.empty() || !readAt(gFns.shapeAllocator, allocator) || !readAt(allocator, vtable) ||
      !readAt(vtable + 0x50, alloc))
    return nullptr;
  auto* p = static_cast<GamePath*>(reinterpret_cast<void* (GAMEAPI *)(std::uintptr_t, std::uint64_t, void*)>(
      alloc)(allocator, sizeof(GamePath), nullptr));
  if (!p) return nullptr;
  *p = GamePath{};
  p->vtable = gFns.pathVtable;
  p->refs = 1;
  p->commands = &p->commandStorage;

  if (!d.fills.empty()) gFns.growFills(&p->fills, &p->fills, d.fills.size());
  for (std::size_t i = 0; p->fills.data && i < d.fills.size(); ++i)
    reinterpret_cast<GameFill*>(p->fills.data)[i] = {d.fills[i], 0, nullptr};
  if (!d.strokes.empty()) gFns.growStrokes(&p->strokes, &p->strokes, d.strokes.size());
  for (std::size_t i = 0; p->strokes.data && i < d.strokes.size(); ++i)
    reinterpret_cast<GameStroke*>(p->strokes.data)[i] = {
        d.strokes[i].width, 0.05f, 0, 3.0f, d.strokes[i].argb, 0, nullptr, nullptr};
  gFns.reserveBytes(&p->commandStorage, d.bytes.size());
  if (p->commandStorage.data) {
    std::memcpy(p->commandStorage.data, d.bytes.data(), d.bytes.size());
    p->commandStorage.size = d.bytes.size();
  }
  p->state = 5;
  return p;
}
