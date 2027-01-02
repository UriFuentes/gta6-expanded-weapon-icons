#include <atomic>
#include <chrono>
#include <cstddef>

#include "game/image.h"
#include "native/find_image.h"
#include "native/host.h"
#include "native/memory_guard.h"
#include "native/sdk/vise.h"
#include "plugin/log.h"
#include "preview/preview.h"

// The way in for launchers that load VISE plugins, such as nativ64. VISE does not tell when the player
// is in the world, so this waits 20 seconds first, as the Windows mod does: the other mods check the
// game's class tables when they start.
namespace {

using Clock = std::chrono::steady_clock;

std::atomic<const vise_host_api_v1*> gApi{nullptr};
ImageInfo gImage{};
std::atomic<bool> gTried{false};
Clock::time_point gFirstTick{};

constexpr host::Launcher kLauncher{
    .log = [](const char* text, std::size_t n, bool error) {
      const auto* a = gApi.load();
      a->log(a->ctx, error ? VISE_LOG_ERROR : VISE_LOG_INFO, {text, n});
    },
    .guarded = guard::run,
    .read = guard::read,
    .write = guard::write,
    .isReadable = guard::isReadable,
    .replacePointer = guard::replacePointer,
};

void onTick(void*, double) {
  if (gTried) return;
  const auto now = Clock::now();
  if (gFirstTick == Clock::time_point{}) gFirstTick = now;
  if (now - gFirstTick < std::chrono::seconds(20) || gTried.exchange(true)) return;
  host::during([] { previewStart(gImage); });
}

vise_str_view_t view(const char* s) { return {s, __builtin_strlen(s)}; }

}  // namespace

extern "C" [[gnu::visibility("default")]] vise_status_t vise_plugin_init(const vise_host_api_v1* api,
                                                                         vise_plugin_info_v1* info) {
  // VISE 1.2.5 for Linux has target_image (interface 1.2) but never an answer, so it is not asked.
  constexpr std::uint16_t kMinor = 1;
  if (!api || !info) return VISE_ERR_INVALID_ARG;
  if (api->abi_major != VISE_ABI_MAJOR || api->abi_minor < kMinor ||
      api->size < offsetof(vise_host_api_v1, invoke_native))
    return VISE_ERR_ABI_MISMATCH;
  info->size = sizeof *info;
  info->abi_major = VISE_ABI_MAJOR;
  info->abi_minor = kMinor;
  info->name = view("Expanded Weapon Icons");
  info->version = view("0.7.0");
  info->author = view("UriFuentes");
  gApi = api;
  host::open(kLauncher);
  logLine("ExpandedWeaponIcons 0.7.0 for Linux (experimental), loaded");
  const auto image = findMappedTitle();
  if (!image) {
    logLine("GTA VI 1.0.2.1 not found: mod idle");
    return VISE_OK;
  }
  if (!guard::install()) return VISE_ERR_UNAVAILABLE;
  gImage = *image;
  vise_handle_t tick{};
  return api->register_tick(api->ctx, onTick, nullptr, &tick);
}

extern "C" [[gnu::visibility("default")]] void vise_plugin_shutdown(const vise_host_api_v1*) { host::close(); }
