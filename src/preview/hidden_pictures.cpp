#include "preview/hidden_pictures.h"

#include <array>
#include <atomic>
#include <cstring>

#include "game/addresses.h"

namespace {

// One on the HUD and up to 16 on the wheel, so this is never full.
std::array<std::atomic<std::uintptr_t>, 24> gHidden{};

std::atomic_ref<std::int8_t> opacityIn(void* picture) {
  return std::atomic_ref(*(static_cast<std::int8_t*>(picture) + widget::kOpacity));
}

}  // namespace

void setPictureHidden(std::uintptr_t picture, bool hidden) {
  if (!picture) return;
  for (auto& h : gHidden) {
    std::uintptr_t now = picture;
    if (h.compare_exchange_strong(now, hidden ? picture : 0) && hidden) return;
  }
  if (!hidden) return;
  for (auto& h : gHidden) {
    std::uintptr_t none = 0;
    if (h.compare_exchange_strong(none, picture)) return;
  }
}

bool isPictureHidden(std::uintptr_t picture) {
  for (const auto& h : gHidden)
    if (h.load(std::memory_order_relaxed) == picture) return picture != 0;
  return false;
}

std::uintptr_t renderPicture(RenderFn game, void* picture, void* a, void* b, void* c) {
  // The name too: should the picture have gone, something else could be at its address by now.
  std::uint32_t name = 0;
  if (!isPictureHidden(reinterpret_cast<std::uintptr_t>(picture))) return game(picture, a, b, c);
  std::memcpy(&name, static_cast<const std::uint8_t*>(picture) + widget::kNameHash, sizeof name);
  if (name != hud::kGunPicture[0]) return game(picture, a, b, c);
  const auto opacity = opacityIn(picture);
  const std::int8_t own = opacity.exchange(0);
  const std::uintptr_t r = game(picture, a, b, c);
  std::int8_t zero = 0;
  opacity.compare_exchange_strong(zero, own);  // unless the game has set another one meanwhile
  return r;
}
