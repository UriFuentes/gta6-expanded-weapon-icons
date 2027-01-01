#include "native/memory_guard.h"

#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cinttypes>
#include <cstdio>
#include <cstring>

namespace {

struct Jump {
  sigjmp_buf env;
  Jump* before;
};
// initial-exec: reading it in a signal handler must not allocate.
[[gnu::tls_model("initial-exec")]] thread_local Jump* volatile gJump = nullptr;

constexpr int kSignals[]{SIGSEGV, SIGBUS};
struct sigaction gBefore[2];
bool gInstalled = false;

void onFault(int sig, siginfo_t* info, void* context) {
  if (Jump* j = gJump; j && info->si_code > 0) {
    // The handler is left without returning, so the signals blocked for it are freed by hand.
    pthread_sigmask(SIG_SETMASK, &static_cast<ucontext_t*>(context)->uc_sigmask, nullptr);
    siglongjmp(j->env, 1);
  }
  const struct sigaction& b = gBefore[sig == SIGBUS];
  if (b.sa_flags & SA_SIGINFO) return b.sa_sigaction(sig, info, context);
  if (b.sa_handler != SIG_DFL && b.sa_handler != SIG_IGN) return b.sa_handler(sig);
  // Nobody else: the faulting instruction runs again and ends the program as it would have.
  sigaction(sig, &b, nullptr);
}

struct Copy {
  void* to;
  const void* from;
  std::size_t n;
};

bool copy(void* to, const void* from, std::size_t n) {
  Copy c{to, from, n};
  return guard::run([](std::uintptr_t a) {
    const auto* k = reinterpret_cast<const Copy*>(a);
    std::memmove(k->to, k->from, k->n);
  }, reinterpret_cast<std::uintptr_t>(&c));
}

// How the page is protected now; -1 if it is not there.
int protectionOf(std::uintptr_t at) {
  std::FILE* f = std::fopen("/proc/self/maps", "re");
  if (!f) return -1;
  char line[512];
  int prot = -1;
  while (prot < 0 && std::fgets(line, sizeof line, f)) {
    std::uintptr_t from = 0, to = 0;
    char r = 0, w = 0, x = 0;
    if (std::sscanf(line, "%" SCNxPTR "-%" SCNxPTR " %c%c%c", &from, &to, &r, &w, &x) == 5 && at >= from && at < to)
      prot = (r == 'r' ? PROT_READ : 0) | (w == 'w' ? PROT_WRITE : 0) | (x == 'x' ? PROT_EXEC : 0);
  }
  std::fclose(f);
  return prot;
}

}  // namespace

namespace guard {

bool install() {
  if (gInstalled) return true;
  for (int i = 0; i < 2; ++i) {
    if (sigaction(kSignals[i], nullptr, &gBefore[i])) return false;
    struct sigaction a = gBefore[i];  // the same mask and stack as the one before it expects
    a.sa_sigaction = onFault;
    a.sa_flags = (a.sa_flags | SA_SIGINFO | SA_ONSTACK) & ~SA_RESETHAND;
    if (sigaction(kSignals[i], &a, nullptr)) return false;
  }
  return gInstalled = true;
}

[[gnu::noinline]] bool run(void (*fn)(std::uintptr_t), std::uintptr_t arg) {
  Jump here;
  here.before = gJump;
  if (sigsetjmp(here.env, 0)) {
    gJump = gJump->before;
    return false;
  }
  gJump = &here;
  fn(arg);
  gJump = here.before;
  return true;
}

bool read(std::uintptr_t at, void* out, std::size_t n) { return copy(out, reinterpret_cast<const void*>(at), n); }
bool write(std::uintptr_t at, const void* in, std::size_t n) { return copy(reinterpret_cast<void*>(at), in, n); }

bool isReadable(std::uintptr_t at, std::size_t n) {
  Copy c{nullptr, reinterpret_cast<const void*>(at), n};
  return run([](std::uintptr_t a) {
    const auto* k = reinterpret_cast<const Copy*>(a);
    const auto* p = static_cast<const volatile char*>(k->from);
    for (std::size_t i = 0; i < k->n; ++i) (void)p[i];
  }, reinterpret_cast<std::uintptr_t>(&c));
}

bool replacePointer(std::uintptr_t at, std::uintptr_t from, std::uintptr_t to) {
  const int prot = protectionOf(at);
  if (at % sizeof to || prot < 0) return false;
  const auto size = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
  void* page = reinterpret_cast<void*>(at & ~(size - 1));
  const bool closed = !(prot & PROT_WRITE);
  if (closed && mprotect(page, size, prot | PROT_READ | PROT_WRITE)) return false;
  const bool done = __atomic_compare_exchange_n(reinterpret_cast<std::uintptr_t*>(at), &from, to, false,
                                                __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  if (closed) mprotect(page, size, prot);
  return done;
}

}  // namespace guard
