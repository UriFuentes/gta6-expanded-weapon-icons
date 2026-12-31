#include "game/memory_view.h"

#include <windows.h>

bool MemoryView::readable(std::uintptr_t at, std::size_t n) {
  if (at < 0x10000 || at > 0x7FFFFFFEFFFF) return false;
  const std::uintptr_t end = at + n;
  while (at < end) {
    auto r = regions_.upper_bound(at);
    if (r != regions_.begin() && std::prev(r)->second.end > at) {
      --r;
    } else {
      MEMORY_BASIC_INFORMATION m{};
      if (!VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof m)) return false;
      const bool ok = m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
                      m.Protect != PAGE_EXECUTE;
      const auto start = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
      r = regions_.insert_or_assign(start, Region{start + m.RegionSize, ok}).first;
    }
    if (!r->second.ok) return false;
    at = r->second.end;
  }
  return true;
}
