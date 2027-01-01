#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <vector>

#include "game/addresses.h"
#include "game/entry_check.h"

namespace {

class Exe {
 public:
  explicit Exe(const char* path) : f_(path, std::ios::binary), h_(0x1000) {
    if (f_) f_.read(h_.data(), h_.size());
  }
  explicit operator bool() const { return static_cast<bool>(f_); }
  bool read(std::uint32_t rva, void* to, std::size_t n) {
    const std::size_t pe = u32(0x3C), sec = pe + 24 + u16(pe + 20);
    for (int i = 0; i < u16(pe + 6); ++i) {
      const std::uint32_t va = u32(sec + 40 * i + 12), raw = u32(sec + 40 * i + 16);
      if (rva < va || rva >= va + raw) continue;
      f_.seekg(static_cast<std::streamoff>(u32(sec + 40 * i + 20)) + rva - va);
      f_.read(static_cast<char*>(to), n);
      return true;
    }
    return false;
  }

 private:
  std::uint32_t u32(std::size_t o) const { std::uint32_t v; std::memcpy(&v, &h_[o], 4); return v; }
  std::uint16_t u16(std::size_t o) const { std::uint16_t v; std::memcpy(&v, &h_[o], 2); return v; }
  std::ifstream f_;
  std::vector<char> h_;
};

// The code as it is after a runner's loader has replaced every `mov reg, gs:[58h]` in it with a
// call. Returns how many it replaced.
int replaceThreadLoads(std::array<std::uint8_t, 32>& code) {
  constexpr std::array<std::uint8_t, 5> kSlot{0x25, 0x58, 0, 0, 0};
  constexpr std::array<std::uint8_t, 9> kCall{0xE8, 0x10, 0x20, 0x30, 0x40, 0x0F, 0x1F, 0x40, 0};
  int n = 0;
  for (std::size_t k = 0; k + 9 <= code.size(); ++k) {
    if (code[k] != 0x65 || (code[k + 1] & 0xFB) != 0x48 || code[k + 2] != 0x8B ||
        (code[k + 3] & 0xC7) != 4 || !std::equal(kSlot.begin(), kSlot.end(), &code[k + 4]))
      continue;
    std::ranges::copy(kCall, &code[k]);
    ++n;
  }
  return n;
}

}  // namespace

TEST(Addresses, MatchTheInstalledGame) {
  int seen = 0, rewritten = 0;
  for (const char* path : {R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)",
                           R"(C:\GTAVI\Grand Theft Auto VI\game\native\darner.exe)"}) {
    Exe exe(path);
    if (!exe) continue;
    ++seen;
    for (const rva::Fn& fn : rva::kAll) {
      rva::Bytes16 got{};
      EXPECT_TRUE(exe.read(fn.rva, got.data(), got.size()));
      EXPECT_EQ(got, fn.bytes) << path << " rva " << std::hex << fn.rva;
    }
    for (const rva::Fn& fn : rva::kDrawing) {
      rva::Bytes16 got{};
      EXPECT_TRUE(exe.read(fn.rva, got.data(), got.size()));
      EXPECT_EQ(got, fn.bytes) << path << " rva " << std::hex << fn.rva;
    }
    const auto onOtherRunners = [&](const rva::Fn& fn) {
      std::array<std::uint8_t, 32> code{};
      EXPECT_TRUE(exe.read(fn.rva, code.data(), code.size()));
      rewritten += replaceThreadLoads(code);
      rva::Bytes16 got{};
      std::copy_n(code.begin(), got.size(), got.begin());
      EXPECT_NE(checkEntry(got, fn.bytes), EntryState::unknown) << path << " rva " << std::hex << fn.rva;
    };
    for (const rva::Fn& fn : rva::kAll) onOtherRunners(fn);
    for (const rva::Fn& fn : rva::kDrawing) onOtherRunners(fn);
    std::uint64_t ofWheel = 0;  // the wheel's table is the one its entry is in
    EXPECT_TRUE(exe.read(rva::kWheelVtable, &ofWheel, sizeof ofWheel));
    EXPECT_EQ(rva::kWheelTick.at, rva::kWheelVtable + 0xC8);
    for (const rva::Entry& e : rva::kEntries) {
      std::uint64_t got = 0;
      EXPECT_TRUE(exe.read(e.at, &got, sizeof got));
      EXPECT_EQ(got, 0x140000000ull + e.original) << path << " entry " << std::hex << e.at;
    }
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
  EXPECT_GE(rewritten, 2 * seen);  // both heap functions
}
