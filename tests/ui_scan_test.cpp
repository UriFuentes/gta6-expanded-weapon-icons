#include <gtest/gtest.h>

#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "game/addresses.h"
#include "game/safe_mem.h"
#include "game/ui_scan.h"

namespace {

constexpr std::uintptr_t kBase = 0x7000000000;
constexpr std::uint32_t kPanel = 0x06310470, kImage = 0x0619DBA0;

struct Screen {
  std::deque<std::vector<std::uint8_t>> memory;
  std::deque<std::vector<std::uintptr_t>> lists;
  std::vector<std::string> log, saved;
  UiScan scan{kBase, 0x0B06D000, [this](const std::string& s) { log.push_back(s); },
              [this](int, const std::string& s) { saved.push_back(s); }};

  std::uintptr_t block(std::size_t n) {
    return reinterpret_cast<std::uintptr_t>(memory.emplace_back(n).data());
  }
  std::uintptr_t add(std::uint32_t cls, std::uint32_t name, std::uintptr_t parent) {
    const auto w = block(0x200);
    writeAt(w, kBase + cls);
    writeAt(w + widget::kNameHash, name);
    writeAt(w + widget::kShown, std::uint8_t{1});
    writeAt(w + widget::kOpacity, std::int8_t{-1});
    if (!parent) return w;
    writeAt(w + widget::kParent, parent);
    std::uint32_t n = 0;
    std::uintptr_t old = 0;
    readAt(parent + widget::kChildCount, n);
    readAt(parent + widget::kChildren, old);
    auto& l = lists.emplace_back(n + 1);
    if (n) std::memcpy(l.data(), reinterpret_cast<void*>(old), n * 8ull);
    l[n] = w;
    writeAt(parent + widget::kChildren, reinterpret_cast<std::uintptr_t>(l.data()));
    writeAt(parent + widget::kChildCount, n + 1);
    return w;
  }
  int count(const std::string& part) const {
    int n = 0;
    for (const auto& l : log) n += l.find(part) != std::string::npos;
    return n;
  }
};

const UiScan::Names kNames{{0xABCD1234, "gun Duke 556"}};

}  // namespace

TEST(UiScan, FindsAGunsNameInAPictureAndBehindPointers) {
  Screen s;
  const auto root = s.add(kPanel, 1, 0);
  const auto direct = s.add(kImage, 2, root), behind = s.add(kImage, 3, root),
             far = s.add(kImage, 4, root), hidden = s.add(kImage, 5, root);
  writeAt(direct + 0x1A0, 0xABCD1234u);
  const auto brush = s.block(0x80), texture = s.block(0x80), brush2 = s.block(0x80);
  writeAt(behind + 0x168, brush);
  writeAt(brush + 0x14, 0xABCD1234u);
  writeAt(far + 0x168, brush2);
  writeAt(brush2 + 0x20, texture);
  writeAt(texture + 0x0C, 0xABCD1234u);
  writeAt(hidden + 0x1A0, 0xABCD1234u);
  writeAt(hidden + widget::kShown, std::uint8_t{0});
  for (int i = 0; i < 3; ++i) s.scan.tick({root}, kNames, 0, false, 1000 * i);
  EXPECT_EQ(s.count("picture? gun Duke 556"), 3);
  EXPECT_EQ(s.count("at +1A0 of 619DBA0/00000002"), 1);
  EXPECT_EQ(s.count("at +168>+14 of 619DBA0/00000003"), 1);
  EXPECT_EQ(s.count("at +168>+20>+C of 619DBA0/00000004"), 1);
}

TEST(UiScan, SavesAScreenOnceWhenItIsNewAndStill) {
  Screen s;
  const auto root = s.add(kPanel, 1, 0);
  for (std::uint32_t i = 0; i < 40; ++i) s.add(kImage, 100 + i, root);
  s.scan.tick({root}, kNames, 0, false, 0);
  EXPECT_TRUE(s.saved.empty());  // still opening, for all it knows
  s.scan.tick({root}, kNames, 0, false, 400);
  ASSERT_EQ(s.saved.size(), 1u);
  s.scan.tick({root}, kNames, 0, false, 800);
  EXPECT_EQ(s.saved.size(), 1u);
  const auto wheel = s.add(kPanel, 2, 0);  // another tree
  for (std::uint32_t i = 0; i < 40; ++i) s.add(kImage, 200 + i, wheel);
  s.scan.tick({root, wheel}, kNames, 0, false, 1200);
  s.scan.tick({root, wheel}, kNames, 0, false, 1600);
  ASSERT_EQ(s.saved.size(), 2u);
  EXPECT_NE(s.saved[1].find("000000C8"), std::string::npos);
}

TEST(UiScan, SavesAScreenWhenAskedAndWhenTheGunChanges) {
  Screen s;
  const auto root = s.add(kPanel, 1, 0), text = s.add(rva::kTextVtable, 2, root);
  const auto words = s.block(16);
  std::memcpy(reinterpret_cast<void*>(words), "30 / 90", 8);
  writeAt(text + widget::kString, words);
  s.scan.tick({root}, kNames, 0, true, 0);
  ASSERT_EQ(s.saved.size(), 1u);
  EXPECT_NE(s.saved[0].find("\"30 / 90\""), std::string::npos);
  s.scan.tick({root}, kNames, 0xABCD1234, false, 100);
  EXPECT_EQ(s.saved.size(), 1u);
  s.scan.tick({root}, kNames, 0xABCD1234, false, 1000);
  ASSERT_EQ(s.saved.size(), 2u);
  EXPECT_NE(s.saved[1].find("in hand: gun Duke 556"), std::string::npos);
}

TEST(UiScan, BadMemoryIsHarmless) {
  Screen s;
  const auto root = s.add(kPanel, 1, 0), image = s.add(kImage, 2, root);
  writeAt(image + 0x168, std::uintptr_t{0x123456789AB8});
  writeAt(image + widget::kChildCount, 0xFFFFFFFFu);
  s.scan.tick({root, 0x20000, 0}, kNames, 0, true, 0);
  EXPECT_EQ(s.saved.size(), 1u);
}
