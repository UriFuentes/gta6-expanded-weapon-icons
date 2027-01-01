#include <gtest/gtest.h>

#include "native/host.h"
#include "native/memory_guard.h"

int main(int argc, char** argv) {
  guard::install();
  static constexpr host::Launcher kTest{
      .log = [](const char*, std::size_t, bool) {}, .guarded = guard::run, .read = guard::read, .write = guard::write,
      .isReadable = guard::isReadable, .replacePointer = guard::replacePointer};
  host::open(kTest);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
