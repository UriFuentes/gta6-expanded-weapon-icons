#include <atomic>
#include <cstddef>

#include "game/image.h"
#include "native/host.h"
#include "native/sdk/pengvin_mod.h"
#include "plugin/log.h"
#include "preview/preview.h"

// The way in for launchers with PengVIn's mod interface. Nothing happens until the player is in the
// world: by then the other mods have checked the game and put in what they need.
namespace {

std::atomic<const pengvin_host_api_t*> gApi{nullptr};
ImageInfo gImage{};
bool gTried = false;  // script thread only

constexpr host::Launcher kLauncher{
    .log = [](const char* text, std::size_t n, bool error) {
      const auto* a = gApi.load();
      a->log(a->ctx, error ? PENGVIN_LOG_ERROR : PENGVIN_LOG_INFO, {reinterpret_cast<const std::uint8_t*>(text), n});
    },
    .guarded = [](void (*fn)(std::uintptr_t), std::uintptr_t arg) {
      const auto& m = gApi.load()->memory_ext;
      return m.run_guarded(m.ctx, fn, arg, nullptr, nullptr);
    },
    .read = [](std::uintptr_t at, void* out, std::size_t n) {
      return gApi.load()->memory.read(at, static_cast<std::uint8_t*>(out), n);
    },
    .write = [](std::uintptr_t at, const void* in, std::size_t n) {
      return gApi.load()->memory.write(at, static_cast<const std::uint8_t*>(in), n);
    },
    .isReadable = [](std::uintptr_t at, std::size_t n) { return gApi.load()->memory.is_readable(at, n); },
    .replacePointer = [](std::uintptr_t at, std::uintptr_t from, std::uintptr_t to) {
      const auto& m = gApi.load()->memory_ext;
      return m.patch_live(m.ctx, at, reinterpret_cast<const std::uint8_t*>(&from),
                          reinterpret_cast<const std::uint8_t*>(&to), sizeof to);
    },
};

void onTick(std::uintptr_t, std::uint32_t, double, bool playerReady) {
  if (gTried || !playerReady) return;
  gTried = true;
  host::during([] { previewStart(gImage); });
}

void onShutdown(std::uintptr_t) { host::close(); }

}  // namespace

extern "C" [[gnu::visibility("default")]] bool pengvin_mod_entry(const pengvin_host_api_t* api,
                                                                 pengvin_mod_callbacks_t* callbacks) {
  // The last of the launcher's functions this needs are those of the 1.1 interface.
  if (!api || !callbacks || api->abi_version != PENGVIN_MOD_ABI_VERSION ||
      api->size < offsetof(pengvin_host_api_t, gpu_ext) || callbacks->size < sizeof *callbacks)
    return false;
  gApi = api;
  host::open(kLauncher);
  logLine("ExpandedWeaponIcons 0.6.0 for Linux (experimental), loaded");
  if (api->title_timestamp != kTitleTimeDateStamp || api->title_image_size < kTitleSizeOfImage) {
    logLine("this is not GTA VI 1.0.2.1: mod idle");
    return true;
  }
  gImage = {api->title_base, api->title_image_size};
  callbacks->tick = onTick;
  callbacks->shutdown = onShutdown;
  return true;
}
