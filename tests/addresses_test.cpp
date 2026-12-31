#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <vector>

#include "game/addresses.h"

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

}  // namespace

TEST(Addresses, MatchTheInstalledGame) {
  int seen = 0;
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
    for (const rva::Entry& e : rva::kEntries) {
      std::uint64_t got = 0;
      EXPECT_TRUE(exe.read(e.at, &got, sizeof got));
      EXPECT_EQ(got, 0x140000000ull + e.original) << path << " entry " << std::hex << e.at;
    }
  }
  if (seen == 0) GTEST_SKIP() << "game exe not present";
}
