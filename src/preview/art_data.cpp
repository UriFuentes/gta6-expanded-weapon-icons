#include "preview/art_data.h"

#include <windows.h>

std::span<const std::byte> artFile() {
  HMODULE self = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&artFile), &self))
    return {};
  const HRSRC at = FindResourceW(self, L"GUN_ART", MAKEINTRESOURCEW(10));  // 10 = RT_RCDATA
  const HGLOBAL loaded = at ? LoadResource(self, at) : nullptr;
  const void* data = loaded ? LockResource(loaded) : nullptr;
  if (!data) return {};
  return {static_cast<const std::byte*>(data), SizeofResource(self, at)};
}
