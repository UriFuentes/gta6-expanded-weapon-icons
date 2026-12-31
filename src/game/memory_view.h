#pragma once
#include <cstdint>
#include <map>
#include <type_traits>

#include "game/safe_mem.h"

// Reads memory that may be anything. Asks Windows whether an address is readable before touching
// it, so that following values that only look like pointers causes no faults in the game.
// Remembers the answers: make a new one for every pass. One thread.
class MemoryView {
 public:
  bool copy(void* dst, std::uintptr_t at, std::size_t n) {
    return readable(at, n) && safeCopy(dst, reinterpret_cast<const void*>(at), n);
  }
  template <class T>
  bool read(std::uintptr_t at, T& out) {
    static_assert(std::is_trivially_copyable_v<T>);
    return copy(&out, at, sizeof(T));
  }

 private:
  bool readable(std::uintptr_t at, std::size_t n);
  struct Region {
    std::uintptr_t end;
    bool ok;
  };
  std::map<std::uintptr_t, Region> regions_;  // by start
};
