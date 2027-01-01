#include "native/host.h"

#include <atomic>
#include <thread>

#include "game/safe_mem.h"
#include "plugin/log.h"

namespace {

std::atomic<const host::Launcher*> gLauncher{nullptr};
std::atomic<int> gUsers{0};
std::atomic<bool> gOpen{false};
std::atomic<int> gFailures{0};

}  // namespace

namespace host {

void open(const Launcher& launcher) {
  gLauncher = &launcher;
  gOpen = true;
}

void close() {
  gOpen = false;
  for (int i = 0; i < 500 && gUsers != 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

InUse::InUse() {
  ++gUsers;
  open_ = gOpen;
}
InUse::~InUse() { --gUsers; }

void log(std::string_view line, bool error) {
  if (const auto* l = gLauncher.load()) l->log(line.data(), line.size(), error);
}

void sayFailed() noexcept {
  if (gFailures++ < 5) log("an error in the mod was caught; this frame was skipped", true);
}

bool guarded(void (*fn)(std::uintptr_t), std::uintptr_t arg) { return gLauncher.load()->guarded(fn, arg); }
bool isReadable(std::uintptr_t at, std::size_t n) { return gLauncher.load()->isReadable(at, n); }
bool replacePointer(std::uintptr_t at, std::uintptr_t from, std::uintptr_t to) {
  return gLauncher.load()->replacePointer(at, from, to);
}

}  // namespace host

bool safeCopy(void* dst, const void* src, std::size_t n) {
  return gLauncher.load()->read(reinterpret_cast<std::uintptr_t>(src), dst, n);
}

bool safeWrite(void* dst, const void* src, std::size_t n) {
  return gLauncher.load()->write(reinterpret_cast<std::uintptr_t>(dst), src, n);
}

void logLine(std::string_view line) { host::log(line, false); }
