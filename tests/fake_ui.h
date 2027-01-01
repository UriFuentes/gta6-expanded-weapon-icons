#pragma once
#include <gtest/gtest.h>

#include <array>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <vector>

#include "game/addresses.h"
#include "preview/picture_cover.h"
#include "preview/panel_edits.h"

// Stand-ins for the game's widgets and for the functions that change them.
inline constexpr std::uintptr_t kBase = 0x7000000000;

template <class T>
void put(std::uintptr_t w, std::size_t at, T v) { std::memcpy(reinterpret_cast<void*>(w + at), &v, sizeof v); }
template <class T>
T get(std::uintptr_t w, std::size_t at) { T v; std::memcpy(&v, reinterpret_cast<void*>(w + at), sizeof v); return v; }
inline std::uintptr_t u(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

struct FakeUi {
  std::deque<std::vector<std::uint8_t>> widgets;
  std::deque<std::vector<std::uintptr_t>> lists;
  int heap = 0, made = 0, drawings = 0, repaints = 0, colours = 0, touches = 0;
  bool canInsert = true, paints = true;
  bool deferShapes = false;
  PanelEdits edits;
  Drawing drawing;  // the last one set
  std::map<std::uintptr_t, Drawing> drawingOf;
  std::map<std::uintptr_t, std::uint32_t> paintsOf;
  std::set<std::uintptr_t> hidden;  // drawn transparent
};
inline FakeUi* ui = nullptr;

inline std::uintptr_t make(std::uint32_t cls, std::uint32_t name, std::array<float, 2> size) {
  const auto w = u(ui->widgets.emplace_back(0x200).data());
  put(w, 0, kBase + cls);
  put(w, widget::kNameHash, name);
  put(w, widget::kSize, size);
  put(w, widget::kShown, std::uint8_t{1});
  put(w, widget::kOpacity, std::int8_t{100});
  return w;
}
inline void add(std::uintptr_t panel, std::uintptr_t child, std::uint32_t spare = 0) {
  const auto n = get<std::uint32_t>(panel, widget::kChildCount);
  auto& l = ui->lists.emplace_back(n + 1 + spare);
  if (n) std::memcpy(l.data(), reinterpret_cast<void*>(get<std::uintptr_t>(panel, widget::kChildren)), n * 8ull);
  l[n] = child;
  put(panel, widget::kChildren, u(l.data()));
  put(panel, widget::kChildCount, n + 1);
  put(panel, widget::kChildCapacity, n + 1 + spare);
  put(child, widget::kParent, panel);
}

inline HudFns fakeFns() {
  return {[]() -> void* { ++ui->made; return reinterpret_cast<void*>(make(rva::kShapeVtable, 0, {})); },
          [](void* panel, void* child, std::uint32_t index) -> std::uint8_t {
            EXPECT_EQ(ui->heap, 1);
            const auto n = get<std::uint32_t>(u(panel), widget::kChildCount);
            if (!ui->canInsert) return 0;
            EXPECT_LT(n, get<std::uint32_t>(u(panel), widget::kChildCapacity));
            auto* list = reinterpret_cast<std::uintptr_t*>(get<std::uintptr_t>(u(panel), widget::kChildren));
            const std::uint32_t at = std::min(index, n);
            std::memmove(list + at + 1, list + at, (n - at) * 8ull);
            list[at] = u(child);
            put(u(panel), widget::kChildCount, n + 1);
            put(u(child), widget::kParent, u(panel));
            return 1;
          },
          [](void* w, std::uint32_t f) {
            ++ui->touches;
            if (f == widget::kDirtyShape && ui->paints) ++ui->repaints, ++ui->paintsOf[u(w)];
            ui->colours += f == widget::kDirtyColour;
          },
          [](void* w, std::uint8_t v) { ++ui->touches; put(u(w), widget::kShown, v); },
          [](void*) { ++ui->touches; },
          [](void* saved, std::uint32_t) -> void* { ++ui->heap; put(u(saved), 0, std::uintptr_t{5}); return nullptr; },
          [](std::uintptr_t saved) { --ui->heap; EXPECT_EQ(saved, 5u); },
          [](std::uint64_t, std::uint64_t n) -> void* { return ui->lists.emplace_back(n / 8).data(); },
          [](std::uintptr_t) { return true; },
          [](std::uintptr_t w, Drawing d) { ui->drawingOf[w] = d; ui->drawing = std::move(d); ++ui->drawings; },
          [](std::uintptr_t w) { return ui->paintsOf[w]; },
          [](std::uintptr_t w) { ui->drawingOf.erase(w); },
          [](std::uintptr_t w, bool h) { h ? (void)ui->hidden.insert(w) : (void)ui->hidden.erase(w); },
          [](std::uintptr_t panel, std::uintptr_t picture, PanelEdits::Edit edit) {
            return ui->deferShapes ? ui->edits.request(panel, picture, std::move(edit)) : edit();
          }};
}
// What the player sees of a picture.
inline int seenOpacity(std::uintptr_t w) {
  return ui->hidden.contains(w) ? 0 : get<std::int8_t>(w, widget::kOpacity);
}
