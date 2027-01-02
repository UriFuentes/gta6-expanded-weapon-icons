#include "game/safe_mem.h"

#include <windows.h>

#include <cstring>

// A function of its own: clang guards only the calls in a __try block, not what it builds into it.
__declspec(noinline) static void copyBytes(void* dst, const void* src, std::size_t n) {
  std::memcpy(dst, src, n);
}

bool safeCopy(void* dst, const void* src, std::size_t n) {
  __try {
    copyBytes(dst, src, n);
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
                      GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ||
                      GetExceptionCode() == EXCEPTION_GUARD_PAGE
                  ? EXCEPTION_EXECUTE_HANDLER
                  : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}
