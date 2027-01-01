#pragma once
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Fault-guarded copies: false (and nothing useful in dst) instead of a crash on a bad address.
bool safeCopy(void* dst, const void* src, std::size_t n);
#ifndef _WIN32
// On Linux safeCopy() guards what is read and this what is written to.
bool safeWrite(void* dst, const void* src, std::size_t n);
#endif

template <class T>
bool readAt(std::uintptr_t addr, T& out) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (addr < 0x10000) return false;
  return safeCopy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
}

template <class T>
bool writeAt(std::uintptr_t addr, const T& v) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (addr < 0x10000) return false;
#ifndef _WIN32
  return safeWrite(reinterpret_cast<void*>(addr), &v, sizeof(T));
#else
  return safeCopy(reinterpret_cast<void*>(addr), &v, sizeof(T));
#endif
}
