#pragma once
#include <cstddef>
#include <cstdint>

// Guarded memory access for launchers that do not offer it: a signal handler that ends a guarded call
// where it ran into memory that is not there. Faults outside one go to whoever handled them before.
namespace guard {

bool install();
bool run(void (*fn)(std::uintptr_t), std::uintptr_t arg);
bool read(std::uintptr_t at, void* out, std::size_t n);
bool write(std::uintptr_t at, const void* in, std::size_t n);
bool isReadable(std::uintptr_t at, std::size_t n);
// Puts a pointer into read-only memory, if `from` still stands there.
bool replacePointer(std::uintptr_t at, std::uintptr_t from, std::uintptr_t to);

}  // namespace guard
