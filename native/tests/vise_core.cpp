// The finished library as a plugin of VISE's real Linux core, started as nativ64 starts it, with the game
// file mapped as a launcher maps it. The game's script function is cut down to its first instructions, and
// called here as the game does each frame. Usage: vise_core <VISE folder> <game_scarlett_master.exe> [moved]
#include <asm/prctl.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "game/addresses.h"

using up = std::uintptr_t; using u32 = std::uint32_t;
constexpr up kScriptTick = 0x03DE2550;

int main(int c, char** v) {
  const up kBase = c > 3 ? 0x240000000 : 0x140000000;  // moved: not where the game prefers to be
  std::ifstream f(v[2], std::ios::binary);
  std::vector<char> h(0x1000);
  if (!f.read(h.data(), 0x1000)) return 2;
  auto u = [&](std::size_t o) { u32 x; std::memcpy(&x, &h[o], 4); return x; };
  const std::size_t pe = u(0x3C), sec = pe + 24 + (u(pe + 20) & 0xFFFF), size = u(pe + 80);
  if (mmap(reinterpret_cast<void*>(kBase), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) return 2;
  std::memcpy(reinterpret_cast<void*>(kBase), h.data(), h.size());
  // A copy of the file below it, which is not the game.
  void* copy = mmap(reinterpret_cast<void*>(0x130000000), 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  if (copy != MAP_FAILED) std::memcpy(copy, h.data(), h.size());
  struct Range { up at; std::size_t n; int prot; };
  std::vector<Range> ranges{{kBase, 0x1000, PROT_READ}};
  for (u32 i = 0; i < (u(pe + 6) & 0xFFFF); ++i) {
    const std::size_t s = sec + 40 * i; const u32 c = u(s + 36);
    f.seekg(u(s + 20)); f.read(reinterpret_cast<char*>(kBase + u(s + 12)), std::min(u(s + 16), u(s + 8))); f.clear();
    ranges.push_back({kBase + u(s + 12), (u(s + 8) + 4095u) & ~4095u, PROT_READ | (c >> 31 ? PROT_WRITE : 0) | (c >> 29 & 1 ? PROT_EXEC : 0)});
  }
  // Elsewhere than it prefers, every pointer in it is corrected, as a launcher does.
  for (up at = kBase + u(pe + 24 + 152), stop = at + u(pe + 24 + 156); at < stop && kBase != 0x140000000;) {
    const auto* b = reinterpret_cast<const u32*>(at);
    if (!b[1]) break;
    const auto* e = reinterpret_cast<const std::uint16_t*>(b + 2);
    for (u32 i = 0; i < (b[1] - 8) / 2; ++i) if (e[i] >> 12 == 10) *reinterpret_cast<up*>(kBase + b[0] + (e[i] & 4095)) += kBase - 0x140000000;
    at += b[1];
  }
  const up base = kBase; std::memcpy(reinterpret_cast<void*>(kBase + pe + 24 + 24), &base, 8);
  const unsigned char end[]{0x48, 0x81, 0xC4, 0xD8, 4, 0, 0, 0x5B, 0x5D, 0x5F, 0x5E, 0x41, 0x5C, 0x41, 0x5D, 0x41, 0x5E, 0x41, 0x5F, 0xC3};
  std::memcpy(reinterpret_cast<void*>(kBase + kScriptTick + 19), end, sizeof end);
  for (const Range& r : ranges) mprotect(reinterpret_cast<void*>(r.at), r.n, r.prot);
  // What a game thread has: its block of thread storage, with the number of the script thread.
  static up teb[64], slots[64]; static char block[0x2000];
  teb[0x58 / 8] = reinterpret_cast<up>(slots); slots[0] = reinterpret_cast<up>(block);
  syscall(SYS_arch_prctl, ARCH_SET_GS, teb);

  setenv("VISE_LINUX_DISABLE", "1", 1);
  void* lib = dlopen((std::string(v[1]) + "/libvise_core.so").c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!lib) return std::puts(dlerror()), 2;
  const auto start = reinterpret_cast<int (*)(const char*)>(dlsym(lib, "vise_core_bootstrap_utf8"));
  struct { u32 size = 40; int state = 0; u32 loaded = 0, failed = 0; std::uint64_t base = 0, ticks = 0; u32 luau = 0, r = 0; } st;
  const auto get = reinterpret_cast<int (*)(void*)>(dlsym(lib, "vise_core_get_status"));
  if (start(v[1]) != 1) return std::puts("VISE refused to start"), 2;
  const u32 entries[]{rva::kMinimapTick.at, rva::kWheelTick.at, rva::kImageRender.at};
  up game[3]; for (int i = 0; i < 3; ++i) game[i] = *reinterpret_cast<up*>(kBase + entries[i]);
  const auto taken = [&] { int n = 0; for (int i = 0; i < 3; ++i) n += *reinterpret_cast<up*>(kBase + entries[i]) != game[i]; return n; };
  const auto tick = reinterpret_cast<void (__attribute__((ms_abi)) *)(void*)>(kBase + kScriptTick);
  double at = -1;
  for (int i = 0; i < 4000 && taken() < 3; ++i) { usleep(10000); get(&st); if (st.loaded + st.failed) { if (at < 0) at = i / 100.0; tick(block); } }
  get(&st);
  const bool ok = st.loaded == 1 && !st.failed && taken() == 3;
  std::printf("plugins loaded %u, failed %u, ticks %llu, places taken in the game %d\n%s\n", st.loaded, st.failed,
              static_cast<unsigned long long>(st.ticks), taken(), ok ? "ALL OK" : "FAILED");
  std::fflush(stdout);
  _exit(!ok);
}
