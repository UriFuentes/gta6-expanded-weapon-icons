#pragma once
#include <cstdint>

#include "core/shape_path.h"

// Paints a drawing inside a game shape widget. The widget gets its own copy of its class table
// with the render entry replaced, so no other widget is affected. From Stash Breakdown.
struct PaintFns {
  void (*widgetRender)(void* widget, void* node);
  std::uint8_t (*nodeValid)(void* node);
  void (*reserveBytes)(void* vec, std::uint64_t capacity);
  void (*growFills)(void* vec, void* same, std::uint64_t count);
  void (*growStrokes)(void* vec, void* same, std::uint64_t count);
  void (*setNodePath)(void* node, void* path);
  std::uintptr_t shapeAllocator = 0;  // address of the allocator pointer
  std::uintptr_t pathVtable = 0;
};

// Before the first widget is adopted. False if the class table is not the expected one.
bool paintInit(const PaintFns& fns, std::uintptr_t shapeVtable, std::uintptr_t shapeRender);
bool paintAdoptShape(std::uintptr_t widget);
// What an adopted shape shows from its next repaint on. Any thread.
void paintSet(std::uintptr_t widget, Drawing drawing);
// Times this shape was repainted with a drawing. Any thread.
std::uint32_t paintCount(std::uintptr_t widget);
// The shape is gone.
void paintForget(std::uintptr_t widget);
// A path object holding the drawing, made from the game's own allocations; null if that
// failed. The node takes ownership.
void* makeGamePath(const Drawing& drawing);
