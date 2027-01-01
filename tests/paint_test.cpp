#include <gtest/gtest.h>
#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <vector>

#include "drawing_reader.h"
#include "game/addresses.h"
#include "art.h"
#include "preview/paint.h"

// Runs the game's own path code, from the file on disk, against the paths this mod builds.
// Only a few self-contained functions run; the game itself is never started or touched.
namespace {

constexpr std::uintptr_t kBase = 0x140000000;

void* gCaptured = nullptr;
int gAttached = 0;

struct Allocator {
  void** vtable;
};
void* fakeAlloc(void*, std::uint64_t n, void*) { return std::calloc(1, n); }
void* fakeRealloc(void*, void* p, std::uint64_t n) { return std::realloc(p, n); }
// Allocates from whichever heap holds `owner`.
void* fakeAllocNear(void*, void* owner, std::uint64_t n) { return owner ? std::calloc(1, n) : nullptr; }
void fakeFree(void*, void* p) { std::free(p); }

template <class F>
F fn(std::uint32_t r) { return reinterpret_cast<F>(kBase + r); }

void patchJump(std::uint32_t r, void* to) {
  std::uint8_t b[12]{0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
  std::memcpy(b + 2, &to, 8);
  std::memcpy(reinterpret_cast<void*>(kBase + r), b, sizeof b);
}

// The image at its own base, without imports or initialisation.
bool mapGame() {
  static const bool ok = [] {
    std::ifstream f(R"(C:\GTAVI\Grand Theft Auto VI\game\game_scarlett_master.exe)", std::ios::binary);
    if (!f) return false;
    std::vector<char> h(0x1000);
    f.read(h.data(), h.size());
    auto u32 = [&](std::size_t o) { std::uint32_t v; std::memcpy(&v, &h[o], 4); return v; };
    auto u16 = [&](std::size_t o) { std::uint16_t v; std::memcpy(&v, &h[o], 2); return v; };
    const std::size_t pe = u32(0x3C), sec = pe + 24 + u16(pe + 20);
    if (!VirtualAlloc(reinterpret_cast<void*>(kBase), u32(pe + 24 + 56), MEM_RESERVE | MEM_COMMIT,
                      PAGE_EXECUTE_READWRITE))
      return false;
    for (int i = 0; i < u16(pe + 6); ++i) {
      const std::size_t s = sec + 40 * i;
      f.seekg(u32(s + 20));
      f.read(reinterpret_cast<char*>(kBase + u32(s + 12)), std::min(u32(s + 16), u32(s + 8)));
      f.clear();
    }
    static void* vt[32]{};
    vt[0x50 / 8] = reinterpret_cast<void*>(&fakeAlloc);
    vt[0x58 / 8] = reinterpret_cast<void*>(&fakeRealloc);
    vt[0x60 / 8] = reinterpret_cast<void*>(&fakeFree);
    vt[0x70 / 8] = reinterpret_cast<void*>(&fakeAllocNear);
    static Allocator a{vt};
    *reinterpret_cast<Allocator**>(kBase + rva::kShapeAllocator) = &a;
    patchJump(rva::kSetNodePath.rva, reinterpret_cast<void*>(+[](void*, void* p) { gCaptured = p; ++gAttached; }));
    patchJump(rva::kNodeValid.rva, reinterpret_cast<void*>(+[](void*) -> std::uint8_t { return 1; }));
    patchJump(rva::kWidgetRender.rva, reinterpret_cast<void*>(+[](void*, void*) {}));
    return paintInit({fn<void (*)(void*, void*)>(rva::kWidgetRender.rva),
                      fn<std::uint8_t (*)(void*)>(rva::kNodeValid.rva),
                      fn<void (*)(void*, std::uint64_t)>(rva::kReserveBytes.rva),
                      fn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowFills.rva),
                      fn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowStrokes.rva),
                      fn<void (*)(void*, void*)>(rva::kSetNodePath.rva),
                      kBase + rva::kShapeAllocator, kBase + rva::kPathVtable},
                     kBase + rva::kShapeVtable, kBase + rva::kShapeRender.rva);
  }();
  return ok;
}

// The path as the game's renderer reads it.
void readWithGame(void* path, std::vector<ReadPath>& paths) {
  std::uint32_t pos = 0;
  for (;;) {
    float start[6]{}, v[6]{};
    std::uint32_t style[3]{};
    const auto kind = fn<std::uint64_t (*)(void*, std::uint32_t*, float*, std::uint32_t*)>(0x00EAB010)(path, &pos, start, style);
    if (kind == 0) return;
    ReadPath p{static_cast<int>(style[0]), static_cast<int>(style[2]), kind == 2, {{'M', {start[0] / 20, start[1] / 20}}}};
    while (const auto n = fn<std::uint64_t (*)(void*, std::uint32_t*, float*)>(0x0070B290)(path, &pos, v)) {
      if (n == 1) p.commands.push_back({'L', {v[0] / 20, v[1] / 20}});
      if (n == 2) p.commands.push_back({'Q', {v[0] / 20, v[1] / 20, v[2] / 20, v[3] / 20}});
      if (n > 2) throw 9;
    }
    paths.push_back(p);
  }
}

struct Stroke { float width, unit; std::uint32_t caps; float miter; std::uint32_t argb, pad; void *a, *b; };
struct Fill { std::uint32_t argb, pad; void* a; };

Stroke strokeOf(void* path, int i) {
  Stroke s{};
  fn<void (*)(void*, int, Stroke*)>(0x002B8BB0)(path, i, &s);
  return s;
}
Fill fillOf(void* path, int i) {
  Fill f{};
  fn<void (*)(void*, int, Fill*)>(0x00EAC830)(path, i, &f);
  return f;
}

}  // namespace

TEST(Paint, TheGameReadsBackExactlyWhatWasDrawn) {
  if (!mapGame()) GTEST_SKIP() << "game exe not present";
  // Everything there is art for, and all parts of a gun at once, more than can ever be fitted.
  std::vector<Drawing> all;
  for (const GunArt& gun : art()) {
    std::vector<const PartArt*> every;
    for (const PartArt& p : gun.parts) all.push_back(draw(p, 0.75f)), every.push_back(&p);
    if (!every.empty()) all.push_back(drawParts(every, 0.75f));
    every.clear();
    for (const PartArt& p : gun.pieces) every.push_back(&p);
    all.push_back(drawParts(every, 0.75f));
  }
  ASSERT_GT(all.size(), 700u);
  for (const Drawing& d : all) {
    void* path = makeGamePath(d);
    ASSERT_TRUE(path);
    std::vector<ReadPath> got;
    readWithGame(path, got);
    const auto want = readDrawing(d);
    ASSERT_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
      ASSERT_EQ(got[i].fill, want[i].fill);
      EXPECT_EQ(got[i].stroke, want[i].stroke);
      EXPECT_EQ(got[i].newLayer, want[i].newLayer);
      ASSERT_EQ(got[i].commands.size(), want[i].commands.size());
      for (std::size_t k = 0; k < want[i].commands.size(); ++k) {
        EXPECT_EQ(got[i].commands[k].op, want[i].commands[k].op);
        for (int n = 0; n < 4; ++n) EXPECT_EQ(got[i].commands[k].v[n], want[i].commands[k].v[n]);
      }
    }
    for (std::size_t i = 0; i < d.strokes.size(); ++i) {
      EXPECT_EQ(strokeOf(path, int(i) + 1).width, d.strokes[i].width);
      EXPECT_EQ(strokeOf(path, int(i) + 1).argb, d.strokes[i].argb);
    }
    for (std::size_t i = 0; i < d.fills.size(); ++i) EXPECT_EQ(fillOf(path, int(i) + 1).argb, d.fills[i]);
    // The game's own destructor frees it all.
    fn<void* (*)(void*, int)>(0x001823F0)(path, 1);
  }
}

TEST(Paint, BuildsTheSameKindOfPathAsTheGamesOwnEllipse) {
  if (!mapGame()) GTEST_SKIP() << "game exe not present";
  const float centre[2]{30, 40};
  const Fill fill{0xFF102030, 0, nullptr};
  const Stroke stroke{60, 0.05f, 0, 3, 0xFF405060, 0, nullptr, nullptr};
  gCaptured = nullptr;
  fn<void (*)(void*, const float*, float, float, const Fill*, const Stroke*)>(0x016D63C0)(
      &gAttached, centre, 20, 20, &fill, &stroke);
  auto* theirs = static_cast<std::uint8_t*>(gCaptured);
  ASSERT_TRUE(theirs);
  ShapePainter p;
  p.layer(0xFF102030, 0xFF405060, 3);
  p.circle(30, 40, 20);
  auto* ours = static_cast<std::uint8_t*>(makeGamePath(p.finish()));
  EXPECT_EQ(std::memcmp(ours, theirs, 0x18), 0);  // vtable, references, state
  const Stroke a = strokeOf(ours, 1), b = strokeOf(theirs, 1);
  EXPECT_EQ(a.width, b.width);
  EXPECT_EQ(a.caps, b.caps);
  EXPECT_EQ(a.argb, b.argb);
  std::vector<ReadPath> pa, pb;
  readWithGame(ours, pa);
  readWithGame(theirs, pb);
  ASSERT_EQ(pa.size(), 1u);
  ASSERT_EQ(pb.size(), 1u);
  EXPECT_EQ(pa[0].newLayer, pb[0].newLayer);
  EXPECT_EQ(pa[0].fill, pb[0].fill);
  EXPECT_EQ(pa[0].stroke, pb[0].stroke);
  auto left = [](const ReadPath& r) { float m = 1e9f; for (auto& c : r.commands) m = std::min(m, c.v[c.op == 'Q' ? 2 : 0]); return m; };
  EXPECT_NEAR(left(pa[0]), 10, 0.01);
  EXPECT_NEAR(left(pb[0]), 10, 0.01);
}

TEST(Paint, PaintsOnlyWhenShownAndDirty) {
  if (!mapGame()) GTEST_SKIP() << "game exe not present";
  std::vector<std::uint8_t> w(0x178);
  ASSERT_TRUE(paintAdoptShape(reinterpret_cast<std::uintptr_t>(w.data())));
  auto render = [&] {
    auto** vt = *reinterpret_cast<void***>(w.data());
    reinterpret_cast<void (*)(void*, void*)>(vt[31])(w.data(), &w);
  };
  const auto at = reinterpret_cast<std::uintptr_t>(w.data());
  paintSet(at, draw(art()[0].parts[0], 1));
  const auto before = paintCount(at);
  gAttached = 0;
  w[widget::kShown] = 1;
  render();
  EXPECT_EQ(gAttached, 0);
  w[widget::kDirty + 1] = 2;
  render();
  EXPECT_EQ(gAttached, 2);  // the old one cleared, the new one set
  EXPECT_TRUE(gCaptured);
  w[widget::kShown] = 0;
  render();
  EXPECT_EQ(paintCount(at), before + 1);
  // Another shape has nothing to show yet, and this one nothing any more once it is forgotten.
  std::vector<std::uint8_t> other(0x178);
  ASSERT_TRUE(paintAdoptShape(reinterpret_cast<std::uintptr_t>(other.data())));
  EXPECT_EQ(paintCount(reinterpret_cast<std::uintptr_t>(other.data())), 0u);
  paintForget(at);
  w[widget::kShown] = 1;
  gAttached = 0;
  render();
  EXPECT_EQ(gAttached, 0);
  EXPECT_EQ(paintCount(at), 0u);
  // Every other entry is still the game's own.
  const auto* vt = *reinterpret_cast<std::uintptr_t**>(w.data());
  const auto* game = reinterpret_cast<std::uintptr_t*>(kBase + rva::kShapeVtable);
  for (int i = -1; i < 76; ++i)
    if (i != 31) EXPECT_EQ(vt[i], game[i]) << i;
}
