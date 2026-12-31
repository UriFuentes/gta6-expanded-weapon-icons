#include "plugin/log.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

std::filesystem::path logFolder() {
  HMODULE self = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&logFolder), &self);
  wchar_t buf[MAX_PATH * 4]{};
  DWORD n = GetModuleFileNameW(self, buf, static_cast<DWORD>(std::size(buf)));
  const std::filesystem::path file(std::wstring(buf, n));
  return file.parent_path() / file.stem();
}

void logLine(std::string_view line) {
  static std::mutex m;
  try {
    std::lock_guard lock(m);
    static const std::filesystem::path folder = logFolder();
    static const std::filesystem::path path = folder / (folder.filename().string() + ".log");
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::app | std::ios::binary);
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[40];
    wsprintfA(stamp, "%04d-%02d-%02d %02d:%02d:%02d.%03d ", t.wYear, t.wMonth, t.wDay,
              t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    f << stamp << line << "\r\n";
  } catch (...) {
  }
}
