// The finished library in a stand-in for a launcher, with the real game file mapped where the game runs.
// The game's own class tables, path code and function entries are used; functions that need a running
// game are replaced by stand-ins with the game's calling convention, entered by a jump as a hook would.
// Usage: whole_mod <library> <game_scarlett_master.exe> [vise]
// The Windows mod runs in the same stand-in, built with clang-cl and run with Wine; it needs no launcher.
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include "fake_host.h"
#endif
#include "game/addresses.h"
#include "game/image.h"
#include "preview/art_data.h"
#include "preview/gun_art.h"

#define MS __attribute__((ms_abi))
using u8 = std::uint8_t; using u32 = std::uint32_t; using u64 = std::uint64_t; using up = std::uintptr_t;
constexpr up kBase = 0x140000000;
int gBad = 0;
#define CHECK(x) do { const bool ok_ = (x); std::printf("%s  %s\n", ok_ ? "ok  " : "FAIL", #x); gBad += !ok_; } while (0)

template <class T> void put(up w, std::size_t at, T v) { std::memcpy(reinterpret_cast<void*>(w + at), &v, sizeof v); }
template <class T> T get(up w, std::size_t at) { T v; std::memcpy(&v, reinterpret_cast<void*>(w + at), sizeof v); return v; }
std::deque<std::vector<u64>> store;
up block(std::size_t n) { return reinterpret_cast<up>(store.emplace_back(n / 8 + 1).data()); }

up make(u32 cls, u32 name, float x, float y) {
  const up w = block(0x200);
  put(w, 0, kBase + cls); put(w, widget::kNameHash, name); put(w, widget::kSize, std::array{x, y});
  put(w, widget::kShown, u8{1}); put(w, widget::kOpacity, std::int8_t{100});
  return w;
}
void add(up panel, up child) {
  const u32 n = get<u32>(panel, widget::kChildCount);
  const up l = block((n + 1) * 8);
  if (n) std::memcpy(reinterpret_cast<void*>(l), reinterpret_cast<void*>(get<up>(panel, widget::kChildren)), n * 8);
  put(l, n * 8, child);
  put(panel, widget::kChildren, l); put(panel, widget::kChildCount, n + 1); put(panel, widget::kChildCapacity, n + 1);
  put(child, widget::kParent, panel);
}
up childNamed(up p, u32 name) {
  for (u32 i = 0; i < get<u32>(p, widget::kChildCount); ++i) {
    const up c = get<up>(get<up>(p, widget::kChildren), i * 8);
    if (get<u32>(c, widget::kNameHash) == name) return c;
  }
  return 0;
}

// The game.
int heap = 0, ticks = 0, wheelTicks = 0, paths = 0; int drawnWith = -1;
up ped, weapons, selected, refPtr, gunObject, inv; std::vector<std::pair<u64, up>> lists;
MS void* newShape() { return reinterpret_cast<void*>(make(rva::kShapeVtable, 0, 0, 0)); }
MS u8 insertChild(void* pp, void* cc, u32 index) {
  const up p = reinterpret_cast<up>(pp), c = reinterpret_cast<up>(cc);
  const u32 n = get<u32>(p, widget::kChildCount), at = std::min(index, n);
  if (n >= get<u32>(p, widget::kChildCapacity)) return 0;
  auto* l = reinterpret_cast<up*>(get<up>(p, widget::kChildren));
  std::memmove(l + at + 1, l + at, (n - at) * 8); l[at] = c;
  put(p, widget::kChildCount, n + 1); put(c, widget::kParent, p);
  return 1;
}
MS void markDirty(void* w, u32 f) { const up a = reinterpret_cast<up>(w); put(a, widget::kDirty, get<u32>(a, widget::kDirty) | f); }
MS void setVisible(void* w, u8 v) { put(reinterpret_cast<up>(w), widget::kShown, v); }
MS void invalidateLayout(void*) {}
MS void* heapEnter(void* saved, u32) { ++heap; put(reinterpret_cast<up>(saved), 0, up{5}); return nullptr; }
MS void heapLeave(up s) { heap -= s == 5; }
MS void* heapAlloc(u64, u64 n) { return reinterpret_cast<void*>(block(n)); }
MS void widgetRender(void*, void*) {}
MS u8 nodeValid(void*) { return 1; }
MS void setNodePath(void*, void* p) { paths += p != nullptr; }
MS up playerInventory() { return inv; }
MS up childrenOf(up, const u64* id) { for (const auto& [i, l] : lists) if (i == id[0]) return l; return 0; }
MS up pedWeapons(u32 id) { return id == 42 ? weapons : 0; }
MS up selectedFn(up s, u32) { return s == weapons + held::kSelection ? selected : 0; }
MS up heldObject(u32, u64) { return reinterpret_cast<up>(&refPtr); }
MS up weaponOfObject(u32 id) { return id == 99 ? gunObject : 0; }
MS void minimapTick(void*) { ++ticks; }
MS void wheelTick(void*) { ++wheelTicks; }
MS up imageRender(void* w, void*, void*, void*) { drawnWith = get<std::int8_t>(reinterpret_cast<up>(w), widget::kOpacity); return 77; }
MS void* alloc(void*, u64 n, void*) { return std::calloc(1, n); }
MS void* reallocate(void*, void* p, u64 n) { return std::realloc(p, n); }
MS void release(void*, void* p) { std::free(p); }
MS void* allocNear(void*, void* o, u64 n) { return o ? std::calloc(1, n) : nullptr; }

void jump(u32 rva, void* to) {
  u8 b[12]{0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
  std::memcpy(b + 2, &to, 8); std::memcpy(reinterpret_cast<void*>(kBase + rva), b, 12);
}
#define J(r, f) jump(r, reinterpret_cast<void*>(&f))

bool mapGame(const char* file) {
  std::ifstream f(file, std::ios::binary);
  std::vector<char> h(0x1000);
  if (!f.read(h.data(), 0x1000)) return false;
  auto u = [&](std::size_t o) { u32 v; std::memcpy(&v, &h[o], 4); return v; };
  const std::size_t pe = u(0x3C), sec = pe + 24 + (u(pe + 20) & 0xFFFF);
#ifdef _WIN32
  if (!VirtualAlloc(reinterpret_cast<void*>(kBase), u(pe + 80), MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return false;
#else
  if (mmap(reinterpret_cast<void*>(kBase), u(pe + 80), PROT_READ | PROT_WRITE | PROT_EXEC,
           MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) return false;
#endif
  for (u32 i = 0; i < (u(pe + 6) & 0xFFFF); ++i) {
    const std::size_t s = sec + 40 * i;
    f.seekg(u(s + 20)); f.read(reinterpret_cast<char*>(kBase + u(s + 12)), std::min(u(s + 16), u(s + 8))); f.clear();
  }
  std::memcpy(reinterpret_cast<void*>(kBase), h.data(), h.size());
  return true;
}

up newItem(u64 id, u32 name, u32 category, u32 slot, bool fitted) {
  const up info = block(0x40), it = block(0x80);
  put(info, item_info::kName, name); put(info, item_info::kCategory, category);
  put(it, item::kId, id); put(it, item::kId + 8, ~id); put(it, item::kInfo, info); put(it, item::kSlot, slot);
  put(it, item::kMarks, u8{fitted});
  return it;
}
up entryNamed(u32 name) { const up e = block(0x40); put(e, entry::kName, name); return e; }

// Through the class table, as the game does it, with values in the registers a Windows function has to keep.
bool keepsRegisters(u32 entry, void* w) {
  const u64 fn = get<u64>(kBase, entry);
  u64 a = 0x1111, b = 0x2222; double x = 0;
  alignas(16) static const double want[2]{1.5, 2.5};
  __asm__ volatile("mov %%rsp, %%r12\n sub $64, %%rsp\n and $-16, %%rsp\n movapd %[w], %%xmm6\n movapd %[w], %%xmm15\n"
                   "xor %%edx, %%edx\n xor %%r8d, %%r8d\n xor %%r9d, %%r9d\n call *%[fn]\n mov %%r12, %%rsp\n"
                   "addpd %%xmm15, %%xmm6\n movsd %%xmm6, %[x]\n"
                   : "+S"(a), "+D"(b), "+c"(w), [x] "=m"(x)
                   : [fn] "b"(fn), [w] "m"(want)
                   : "rax", "rdx", "r8", "r9", "r10", "r11", "r12", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5",
                     "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15", "memory", "cc");
  return a == 0x1111 && b == 0x2222 && x == 3.0;
}
void renderShape(up s) {
  reinterpret_cast<MS void (*)(void*, void*)>(get<up>(get<up>(s, 0), 31 * 8))(reinterpret_cast<void*>(s), &store);
  put(s, widget::kDirty, u32{0});
}
int opacityDrawn(up picture) {
  drawnWith = -1;
  const auto fn = reinterpret_cast<MS up (*)(void*, void*, void*, void*)>(get<up>(kBase, rva::kImageRender.at));
  return fn(reinterpret_cast<void*>(picture), nullptr, nullptr, nullptr) == 77 ? drawnWith : -2;
}

int main(int c, char** v) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  if (!mapGame(v[2])) return std::puts("cannot map the game file"), 2;
  J(0x00FDE7D0, newShape); J(0x01998580, insertChild); J(0x0076C100, markDirty); J(0x00B844A0, setVisible);
  J(0x00CDCEB0, invalidateLayout); J(0x04FC9930, heapEnter); J(0x04FD9D80, heapLeave); J(0x04D9C140, heapAlloc);
  J(0x00591980, widgetRender); J(0x0530D6F0, nodeValid); J(0x00598D50, setNodePath); J(0x02EDE700, playerInventory);
  J(0x05416470, childrenOf); J(0x04F3A1D0, pedWeapons); J(0x00C17400, selectedFn); J(0x051E7160, heldObject);
  J(0x04EAA5A0, weaponOfObject); J(0x00B83EC0, minimapTick); J(0x058C2540, wheelTick); J(0x022CAA20, imageRender);
  static void* vt[32]{}; static void* allocator = vt;
  vt[10] = reinterpret_cast<void*>(&alloc); vt[11] = reinterpret_cast<void*>(&reallocate);
  vt[12] = reinterpret_cast<void*>(&release); vt[14] = reinterpret_cast<void*>(&allocNear);
  put(kBase, rva::kShapeAllocator, &allocator);
#ifdef _WIN32
  DWORD was = 0;
  VirtualProtect(reinterpret_cast<void*>(kBase + 0x5f41000), 0x8a1000, PAGE_READONLY, &was);  // as the game has it
#else
  mprotect(reinterpret_cast<void*>(kBase + 0x5f41000), 0x8a1000, PROT_READ);  // as the game has it
#endif

  if (!loadGunArt(artFile())) return 2;
  const GunArt& duke = *gunWithPicture(0x8539528545AF0273);
  const GunArt& rifle = *gunWithPicture(0x25224C982D7DCC10);
  constexpr u32 kSlide = 0xD2E336FE, kLong = 0x68553697, kStock = 0x0ACBC3F4, kMag = 0x950A6270;

  // The player: the duke with a long barrel in hand, a rifle with another stock in the inventory.
  ped = block(0x100); put(ped, held::kPedId, u32{42}); put(kBase, rva::kPlayerPed, ped);
  weapons = block(0x1600); selected = entryNamed(duke.weapon);
  const up pool = block(0x40), objects = block(0x400), states = block(0x40), ref = block(0x20);
  put(pool, held::kPoolObjects, objects); put(pool, held::kPoolStride, u32{0x100}); put(pool, held::kPoolStates, states);
  put(pool, held::kPoolMask, u32{0x8000000}); put(kBase, rva::kObjectPool, pool);
  put(ref, held::kHandle, u32{0x40000 | 2}); refPtr = ref; put(states, 8, u32{0x8000000 | 0x40000});
  put(objects, 0x200 + held::kPedId, u32{99});
  gunObject = block(0x100); put(gunObject, held::kPartCount, u32{2});
  put(gunObject, held::kParts, entryNamed(kSlide)); put(gunObject, held::kParts + 8, entryNamed(kLong));
  inv = block(0x400); put(inv, inventory::kMap, block(0x100)); put(inv, inventory::kOwner, u32{7});
  const up gunItem = newItem(2, rifle.item, category::kWeapon, 0x1234, true); put(gunItem, item::kWith, u32{7});
  const up kids = block(0x20), two = block(0x10);
  put(two, 0, newItem(3, kStock, 1, 0, true)); put(two, 8, newItem(4, kMag, 1, 0, true));
  put(kids, 8, two); put(kids, 0x10, std::uint16_t{2}); lists.push_back({2, kids});
  const up guns = block(8); put(guns, 0, gunItem); put(inv, inventory::kGuns, guns); put(inv, inventory::kGunCount, u32{1});

  // The HUD and the wheel, and among the HUD's widgets one with a list that points nowhere.
  const up root = make(rva::kPanelVtable, 1, 3840, 2160), minimap = make(0x1234, 2, 500, 500);
  const up broken = make(rva::kPanelVtable, 3, 1, 1);
  const up g1 = make(rva::kPanelVtable, 0x8EB61EEF, 416, 190), g2 = make(rva::kPanelVtable, 0xF0EB7183, 416, 190),
           panel = make(rva::kPanelVtable, 0x7EF48C91, 384, 96), picture = make(rva::kImageVtable, 0xFDFA48E7, 384, 96);
  add(root, minimap); add(root, broken); add(root, g1); add(g1, g2); add(g2, panel); add(panel, picture);
  put(broken, widget::kChildren, up{0x123456789000}); put(broken, widget::kChildCount, u32{3});
  put(picture, widget::kPicture, duke.hudPicture);
  const up wheel_ = make(rva::kWheelVtable, wheel::kWheel, 1560, 1346), sector = make(rva::kPanelVtable, 0x1000, 396, 260),
           inner = make(rva::kPanelVtable, wheel::kPanel, 380, 244),
           wheelPicture = make(rva::kImageVtable, wheel::kGunPicture, rifle.wheel.width * 0.64f, 256 * 0.64f);
  add(root, wheel_); add(wheel_, sector); add(sector, inner); add(inner, wheelPicture);
  put(wheelPicture, widget::kPicture, rifle.wheel.picture);

  // The mod.
  [[maybe_unused]] const bool vise = c > 3 && !std::strcmp(v[3], "vise");
  const u32 entries[]{rva::kMinimapTick.at, rva::kWheelTick.at, rva::kImageRender.at};
  up game[3]; for (int i = 0; i < 3; ++i) game[i] = get<up>(kBase, entries[i]);
  const auto taken = [&] { int n = 0; for (int i = 0; i < 3; ++i) n += get<up>(kBase, entries[i]) != game[i]; return n; };
#ifdef _WIN32
  if (!LoadLibraryA(v[1])) return std::printf("cannot load the mod: %lu\n", GetLastError()), 2;
  CHECK(taken() == 0);  // the other mods go first
  for (int i = 0; i < 400 && taken() < 3; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
#else
  void* lib = dlopen(v[1], RTLD_NOW | RTLD_LOCAL);
  if (!lib) return std::puts(dlerror()), 2;
  pengvin_host_api_t api{}; pengvin_mod_callbacks_t cb{}; cb.size = sizeof cb;
  vise_host_api_v1 host{}; vise_plugin_shutdown_fn stop = nullptr;
  if (vise) {
    const auto init = reinterpret_cast<vise_plugin_entry_fn>(dlsym(lib, "vise_plugin_init"));
    stop = reinterpret_cast<vise_plugin_shutdown_fn>(dlsym(lib, "vise_plugin_shutdown"));
    host = fake::makeVise();
    vise_plugin_info_v1 info{};
    const std::size_t stamp = get<u32>(kBase, 0x3C) + 8;
    put(kBase, stamp, u32{1});
    CHECK(init(&host, &info) == VISE_OK && !fake::gViseTick);  // another build: loaded, but idle
    vise_host_api_v1 old = host; old.abi_major = 2;
    CHECK(init(&old, &info) == VISE_ERR_ABI_MISMATCH);
    put(kBase, stamp, kTitleTimeDateStamp);
    CHECK(init(&host, &info) == VISE_OK && fake::gViseTick);
    CHECK(info.size == sizeof info && info.abi_major == 1 && info.abi_minor == 1 && std::string(info.name.data, info.name.len) == "Expanded Weapon Icons");
    fake::gViseTick(fake::gViseUser, 0.016);
    CHECK(taken() == 0);  // the other mods go first
    std::this_thread::sleep_for(std::chrono::milliseconds(20100));
    fake::gViseTick(fake::gViseUser, 0.016);
    fake::gViseTick(fake::gViseUser, 0.016);
  } else {
    const auto entry = reinterpret_cast<pengvin_mod_entry_fn>(dlsym(lib, "pengvin_mod_entry"));
    api = fake::make();
    api.title_base = kBase; api.title_image_size = kTitleSizeOfImage; api.title_timestamp = kTitleTimeDateStamp;
    pengvin_mod_callbacks_t other{}; other.size = sizeof other;
    pengvin_host_api_t wrong = api; wrong.title_timestamp = 1;
    CHECK(entry(&wrong, &other) && !other.tick);  // another build: loaded, but idle
    CHECK(entry(&api, &cb));
    cb.tick(cb.user, 0, 0.016, false);
    CHECK(taken() == 0);  // nothing before the player is there
    cb.tick(cb.user, 1, 0.016, true);
    cb.tick(cb.user, 2, 0.016, true);
    CHECK(fake::gPatches == 3);
  }
#endif
  CHECK(taken() == 3);

  bool kept = true; double most = 0;
  const auto frame = [&] {
    const auto t = std::chrono::steady_clock::now();
    kept = keepsRegisters(rva::kMinimapTick.at, reinterpret_cast<void*>(minimap)) && kept;
    most = std::max(most, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
    for (up p : {panel, inner}) if (const up s = childNamed(p, 0x57505601); s && get<u32>(s, widget::kDirty)) renderShape(s);
    std::this_thread::sleep_for(std::chrono::milliseconds(9));
  };
  for (int i = 0; i < 40; ++i) frame();
  CHECK(ticks == 40);
  CHECK(kept);
#ifndef _WIN32
  // The list that points nowhere was met and survived; VISE's stand-in must not have heard of it.
  CHECK(vise ? fake::gOthers == 0 : fake::gFaults > 0);
  if (vise) {
    const auto poke = [](up) { *reinterpret_cast<volatile int*>(0x123456789000) = 1; };
    CHECK(!fake::run(0, poke, 0, nullptr, nullptr) && !fake::run(0, poke, 0, nullptr, nullptr));
    CHECK(fake::gOthers == 2);  // faults that are not the mod's go to the handler before it
    std::ifstream maps("/proc/self/maps"); std::string l; bool closed = false;
    while (std::getline(maps, l)) { up a, b; char p[5]; if (std::sscanf(l.c_str(), "%lx-%lx %4s", &a, &b, p) == 3 && a <= kBase + entries[0] && kBase + entries[0] < b) closed = p[1] == '-'; }
    CHECK(closed);  // the class tables are read-only again
  }
#else
  MEMORY_BASIC_INFORMATION m{};
  CHECK(VirtualQuery(reinterpret_cast<void*>(kBase + entries[0]), &m, sizeof m) && m.Protect == PAGE_READONLY);
#endif
  const up shape = childNamed(panel, 0x57505601);
  CHECK(shape && get<u8>(shape, widget::kShown) == 1);
  CHECK(paths > 0 && heap == 0);
  CHECK(opacityDrawn(picture) == 100);  // a barrel goes on top of the game's picture

  // The wheel is found through a picture being redrawn; its rifle has another stock: the whole gun is drawn.
  CHECK(opacityDrawn(wheelPicture) == 100);
  for (int i = 0; i < 40; ++i) frame();
  const up onWheel = childNamed(inner, 0x57505601);
  CHECK(onWheel && get<u8>(onWheel, widget::kShown) == 1);
  CHECK(opacityDrawn(wheelPicture) == 0 && get<std::int8_t>(wheelPicture, widget::kOpacity) == 100);
  CHECK(keepsRegisters(rva::kWheelTick.at, reinterpret_cast<void*>(wheel_)) && wheelTicks == 1);
  CHECK(keepsRegisters(rva::kImageRender.at, reinterpret_cast<void*>(picture)));
  // Parts taken off: the icon is the game's again.
  put(gunObject, held::kPartCount, u32{1});
  for (int i = 0; i < 20; ++i) frame();
  CHECK(get<u8>(shape, widget::kShown) == 0);
  std::printf("      slowest frame %.2f ms\n", most);

#ifndef _WIN32
  // After the launcher has stopped the mod the game goes on, and nothing of the launcher's is called.
  if (vise) { stop(&host); host.log = nullptr; } else cb.shutdown(cb.user);
  dlclose(lib);  // its functions stay in the class tables, so it must not go
  api.memory.read = nullptr; api.memory.write = nullptr; api.log = nullptr; api.memory_ext.run_guarded = nullptr;
  const int before = ticks;
  for (int i = 0; i < 3; ++i) frame();
  CHECK(ticks == before + 3);
  CHECK(opacityDrawn(picture) == 100);
  std::puts("--- log");
  for (const auto& l : fake::gLog) std::puts(l.c_str());
#endif
  std::printf("%s\n", gBad ? "FAILED" : "ALL OK");
  std::fflush(stdout);
  _exit(gBad != 0);
}
