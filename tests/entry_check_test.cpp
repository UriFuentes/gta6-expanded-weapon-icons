#include <gtest/gtest.h>

#include <algorithm>
#include <initializer_list>

#include "game/entry_check.h"

namespace {

const rva::Bytes16 kGame = rva::kWords.bytes;

rva::Bytes16 with(std::initializer_list<int> start) {
  rva::Bytes16 b = kGame;
  std::ranges::transform(start, b.begin(), [](int v) { return static_cast<std::uint8_t>(v); });
  return b;
}

}  // namespace

TEST(EntryCheck, TheGamesOwnCode) { EXPECT_EQ(checkEntry(kGame, kGame), EntryState::original); }

TEST(EntryCheck, KnowsTheUsualHooks) {
  EXPECT_EQ(checkEntry(with({0xE9, 1, 2, 3, 4}), kGame), EntryState::hooked);
  EXPECT_EQ(checkEntry(with({0xE9, 1, 2, 3, 4, 0x90, 0x90}), kGame), EntryState::hooked);
  EXPECT_EQ(checkEntry(with({0xFF, 0x25, 1, 2, 3, 4, 0xCC}), kGame), EntryState::hooked);
  EXPECT_EQ(checkEntry(with({0xFF, 0x25, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8}), kGame),
            EntryState::hooked);
  EXPECT_EQ(checkEntry(with({0x48, 0xB8, 1, 2, 3, 4, 5, 6, 7, 8, 0xFF, 0xE0}), kGame),
            EntryState::hooked);
}

TEST(EntryCheck, AnythingElseIsNotTrusted) {
  EXPECT_EQ(checkEntry({}, kGame), EntryState::unknown);
  EXPECT_EQ(checkEntry(with({0x57}), kGame), EntryState::unknown);
  EXPECT_EQ(checkEntry(rva::kSelected.bytes, kGame), EntryState::unknown);
  // A jump, but the code behind it is not this function's.
  rva::Bytes16 other = with({0xE9, 1, 2, 3, 4});
  other[12] = 0x11;
  EXPECT_EQ(checkEntry(other, kGame), EntryState::unknown);
}

TEST(EntryCheck, WritesTheBytesOut) {
  EXPECT_EQ(bytesText(kGame), "56 57 53 48 83 EC 40 45 31 C9 31 F6 E8 3F AE FF");
}
