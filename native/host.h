#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>

#include <string_view>

// What the mod gets from its launcher in place of Windows.
namespace host {

// What each kind of launcher has to offer: entry_pengvin.cpp and entry_vise.cpp fill it in.
struct Launcher {
  void (*log)(const char* text, std::size_t n, bool error);
  bool (*guarded)(void (*fn)(std::uintptr_t), std::uintptr_t arg);
  bool (*read)(std::uintptr_t at, void* out, std::size_t n);
  bool (*write)(std::uintptr_t at, const void* in, std::size_t n);
  bool (*isReadable)(std::uintptr_t at, std::size_t n);
  bool (*replacePointer)(std::uintptr_t at, std::uintptr_t from, std::uintptr_t to);
};

// Takes the launcher's functions; the table has to stay. Before anything else.
void open(const Launcher& launcher);
// From here on nothing of the launcher's is called any more. Waits for what is still running.
void close();

void log(std::string_view line, bool error);

// Runs fn(arg); false if it ran into memory that is not there. Nothing in `fn` may need unwinding.
bool guarded(void (*fn)(std::uintptr_t), std::uintptr_t arg);
bool isReadable(std::uintptr_t at, std::size_t n);
// Changes a pointer in the game's read-only data, if it still is `from`.
bool replacePointer(std::uintptr_t at, std::uintptr_t from, std::uintptr_t to);

// Held while the game is in a function of this mod. False once the launcher is shutting down.
class InUse {
 public:
  InUse();
  ~InUse();
  InUse(const InUse&) = delete;
  InUse& operator=(const InUse&) = delete;
  explicit operator bool() const { return open_; }

 private:
  bool open_;
};

void sayFailed() noexcept;

// The mod's own work inside one of the game's calls: skipped when the launcher is shutting down, and no
// C++ exception gets out into the game.
template <class F>
void during(F&& work) noexcept {
  const InUse use;
  if (!use) return;
  try {
    work();
  } catch (...) {
    sayFailed();
  }
}

// Milliseconds, in steps like those of the Windows function: the mod takes two calls with the same
// number for one frame.
inline std::uint64_t GetTickCount64() {
  using namespace std::chrono;
  return static_cast<std::uint64_t>(
             duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count()) & ~7ull;
}

}  // namespace host
