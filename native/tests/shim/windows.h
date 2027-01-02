#pragma once
// Just enough for the author's tests on Linux.
#include <sys/mman.h>
#include <cstddef>
#include <cstdint>
using DWORD = unsigned int;
inline constexpr DWORD MEM_RESERVE = 1, MEM_COMMIT = 2, MEM_RELEASE = 4;
inline constexpr DWORD PAGE_NOACCESS = PROT_NONE, PAGE_READONLY = PROT_READ, PAGE_READWRITE = PROT_READ | PROT_WRITE,
                       PAGE_EXECUTE_READWRITE = PROT_READ | PROT_WRITE | PROT_EXEC;
inline void* VirtualAlloc(void* at, std::size_t n, DWORD, DWORD prot) {
  void* p = mmap(at, n, static_cast<int>(prot), MAP_PRIVATE | MAP_ANONYMOUS | (at ? MAP_FIXED_NOREPLACE : 0), -1, 0);
  return p == MAP_FAILED ? nullptr : p;
}
inline bool VirtualFree(void*, std::size_t, DWORD) { return true; }
inline bool VirtualProtect(void* p, std::size_t n, DWORD prot, DWORD*) { return !mprotect(p, n, static_cast<int>(prot)); }
