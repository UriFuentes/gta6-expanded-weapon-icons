#pragma once
// Stand-ins for the two kinds of launcher. PengVIn's: its guarded reads, writes and calls, done with a signal handler.
#include <setjmp.h>
#include <signal.h>
#include <string.h>
#include <sys/mman.h>

#include <string>
#include <vector>

#include "native/sdk/pengvin_mod.h"
#include "native/sdk/vise.h"

namespace fake {
inline thread_local sigjmp_buf* gJump = nullptr;
inline std::vector<std::string> gLog;
inline int gFaults = 0, gPatches = 0;

inline void onSignal(int s) {
  if (!gJump) { signal(s, SIG_DFL); return; }
  siglongjmp(*gJump, 1);
}
inline bool run(uintptr_t, pengvin_guarded_fn fn, uintptr_t arg, uint32_t*, uintptr_t*) {
  sigjmp_buf here, *before = gJump;
  if (sigsetjmp(here, 1)) { gJump = before; ++gFaults; return false; }
  gJump = &here;
  fn(arg);
  gJump = before;
  return true;
}
struct Copy { void* to; const void* from; size_t n; };
inline bool copy(uintptr_t to, uintptr_t from, size_t n) {
  if (to < 0x10000 || from < 0x10000) return false;
  Copy c{reinterpret_cast<void*>(to), reinterpret_cast<const void*>(from), n};
  return run(0, [](uintptr_t a) { auto* k = reinterpret_cast<Copy*>(a); memmove(k->to, k->from, k->n); },
             reinterpret_cast<uintptr_t>(&c), nullptr, nullptr);
}
inline pengvin_host_api_t make() {
  struct sigaction a{};
  a.sa_handler = onSignal;
  a.sa_flags = SA_NODEFER;
  sigaction(SIGSEGV, &a, nullptr);
  sigaction(SIGBUS, &a, nullptr);
  pengvin_host_api_t h{};
  h.abi_version = PENGVIN_MOD_ABI_VERSION;
  h.size = sizeof h;
  h.log = [](uintptr_t, pengvin_log_level_t, pengvin_utf8_t m) {
    gLog.emplace_back(reinterpret_cast<const char*>(m.data), m.len);
  };
  h.memory.read = [](uintptr_t at, uint8_t* out, size_t n) { return copy(reinterpret_cast<uintptr_t>(out), at, n); };
  h.memory.write = [](uintptr_t at, const uint8_t* in, size_t n) { return copy(at, reinterpret_cast<uintptr_t>(in), n); };
  h.memory.is_readable = [](uintptr_t at, size_t n) { std::vector<uint8_t> b(n); return copy(reinterpret_cast<uintptr_t>(b.data()), at, n); };
  h.memory_ext.run_guarded = run;
  h.memory_ext.patch_live = [](uintptr_t, uintptr_t at, const uint8_t* want, const uint8_t* to, size_t n) {
    if (memcmp(reinterpret_cast<void*>(at), want, n)) return false;
    void* page = reinterpret_cast<void*>(at & ~uintptr_t{4095});
    if (mprotect(page, 4096, PROT_READ | PROT_WRITE)) return false;
    memcpy(reinterpret_cast<void*>(at), to, n);
    mprotect(page, 4096, PROT_READ);
    ++gPatches;
    return true;
  };
  return h;
}
// VISE's: a log, one tick callback and the image. It offers no guarded memory. Faults outside the mod's
// guard have to reach the handler that was there before; gOthers counts those.
inline vise_tick_fn gViseTick = nullptr;
inline void* gViseUser = nullptr;
inline volatile sig_atomic_t gOthers = 0;
inline void othersFault(int, siginfo_t*, void*) {
  ++gOthers;
  siglongjmp(*gJump, 1);
}
inline vise_host_api_v1 makeVise() {
  struct sigaction a{};
  a.sa_sigaction = othersFault;
  a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
  sigaction(SIGSEGV, &a, nullptr);
  sigaction(SIGBUS, &a, nullptr);
  vise_host_api_v1 h{};
  h.size = sizeof h;
  h.abi_major = VISE_ABI_MAJOR;
  h.abi_minor = VISE_ABI_MINOR;
  h.log = [](void*, vise_log_level_t, vise_str_view_t m) { gLog.emplace_back(m.data, m.len); };
  h.register_tick = [](void*, vise_tick_fn fn, void* user, vise_handle_t* out) {
    gViseTick = fn; gViseUser = user; *out = {1, 1};
    return VISE_OK;
  };
  h.target_image = [](void*, vise_target_image_info_v1*) { return VISE_ERR_UNAVAILABLE; };  // as on Linux
  return h;
}
}  // namespace fake
