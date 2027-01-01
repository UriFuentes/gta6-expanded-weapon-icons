#include <gtest/gtest.h>

#include <array>
#include <cstring>

#include "game/addresses.h"
#include "preview/hidden_pictures.h"

namespace {

int gDrawnWith = -2, gGameSets = -2;
std::uintptr_t game(void* p, void*, void*, void*) {
  auto* o = static_cast<std::int8_t*>(p) + widget::kOpacity;
  gDrawnWith = *o;
  if (gGameSets != -2) *o = static_cast<std::int8_t>(gGameSets);
  return 7;
}

struct Picture {
  std::array<std::uint8_t, 0x200> b{};
  explicit Picture(std::uint32_t name = hud::kGunPicture[0]) {
    std::memcpy(&b[widget::kNameHash], &name, 4);
    b[widget::kOpacity] = 60;
  }
  std::uintptr_t at() const { return reinterpret_cast<std::uintptr_t>(b.data()); }
  int opacity() const { return static_cast<std::int8_t>(b[widget::kOpacity]); }
  int drawn() {
    gDrawnWith = -2;
    EXPECT_EQ(renderPicture(&game, b.data(), nullptr, nullptr, nullptr), 7u);
    return gDrawnWith;
  }
};

}  // namespace

TEST(HiddenPictures, AreDrawnTransparentAndKeepTheirOpacity) {
  gGameSets = -2;
  Picture p, q;
  EXPECT_EQ(p.drawn(), 60);
  setPictureHidden(p.at(), true);
  setPictureHidden(p.at(), true);
  EXPECT_EQ(p.drawn(), 0);
  EXPECT_EQ(p.opacity(), 60);
  EXPECT_EQ(q.drawn(), 60);
  setPictureHidden(p.at(), false);
  EXPECT_FALSE(isPictureHidden(p.at()));
  EXPECT_EQ(p.drawn(), 60);
  EXPECT_FALSE(isPictureHidden(0));
}

TEST(HiddenPictures, WhatTheGameSetsMeanwhileStays) {
  Picture p;
  setPictureHidden(p.at(), true);
  gGameSets = 80;
  EXPECT_EQ(p.drawn(), 0);
  EXPECT_EQ(p.opacity(), 80);
  gGameSets = -2;
  setPictureHidden(p.at(), false);
}

TEST(HiddenPictures, AnythingElseAtTheAddressIsLeftAlone) {
  Picture p(0x1234);
  setPictureHidden(p.at(), true);
  EXPECT_EQ(p.drawn(), 60);
  setPictureHidden(p.at(), false);
}
