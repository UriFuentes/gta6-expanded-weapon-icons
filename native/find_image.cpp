#include "native/find_image.h"

#include <sys/uio.h>
#include <unistd.h>

#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <vector>

#include "game/addresses.h"
#include "game/entry_check.h"

namespace {

// Through the kernel: false instead of a fault, and the memory of devices is left alone.
bool peek(std::uintptr_t at, void* out, std::size_t n) {
  iovec to{out, n}, from{reinterpret_cast<void*>(at), n};
  return process_vm_readv(getpid(), &to, 1, &from, 1, 0) == static_cast<ssize_t>(n);
}

bool isTitle(std::uintptr_t base) {
  std::array<std::byte, 0x400> head;
  if (!peek(base, head.data(), head.size()) || !imageMatches(head, base)) return false;
  // Not a copy of the file, in which the code is elsewhere.
  rva::Bytes16 live{};
  return peek(base + rva::kSelected.rva, live.data(), sizeof live) &&
         checkEntry(live, rva::kSelected.bytes) != EntryState::unknown;
}

}  // namespace

std::optional<ImageInfo> findMappedTitle() {
  if (isTitle(kTitlePreferredBase)) return ImageInfo{kTitlePreferredBase, kTitleSizeOfImage};
  std::FILE* f = std::fopen("/proc/self/maps", "re");
  if (!f) return std::nullopt;
  std::vector<std::uintptr_t> starts;
  char line[512];
  bool whole = true;  // the start of a line, not the rest of a long one
  while (std::fgets(line, sizeof line, f)) {
    std::uintptr_t from = 0;
    if (whole && !std::strstr(line, " /dev/") && std::sscanf(line, "%" SCNxPTR "-%*x r", &from) == 1) starts.push_back(from);
    whole = std::strchr(line, '\n') != nullptr;
  }
  std::fclose(f);
  for (const std::uintptr_t at : starts)
    if (isTitle(at)) return ImageInfo{at, kTitleSizeOfImage};
  return std::nullopt;
}
