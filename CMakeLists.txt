cmake_minimum_required(VERSION 3.28)
project(ExpandedWeaponIcons LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the .asi must not need the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "" FORCE)
add_compile_options(/W4 /permissive- /utf-8)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

include(cmake/deps.cmake)

add_library(wp_mod STATIC
  src/core/shape_path.cpp
  src/core/clip.cpp
  src/game/widgets.cpp
  src/preview/art_data.cpp
  src/preview/gun_art.cpp
  src/preview/hidden_pictures.cpp
  src/preview/paint.cpp
  src/preview/picture_cover.cpp
  src/preview/hud_icon.cpp
  src/preview/wheel_icons.cpp
  src/preview/preview.cpp
  src/game/safe_mem.cpp
  src/game/image.cpp
  src/game/memory_view.cpp
  src/game/guns.cpp
  src/game/ui_scan.cpp
  src/game/mod.cpp
  src/plugin/log.cpp)
target_include_directories(wp_mod PUBLIC src)
target_link_libraries(wp_mod PUBLIC user32)

add_library(WeaponProbe SHARED src/plugin/dllmain.cpp)
target_link_libraries(WeaponProbe PRIVATE wp_mod)
set_target_properties(WeaponProbe PROPERTIES SUFFIX ".asi" PREFIX "")

set_source_files_properties(src/preview/art.rc PROPERTIES
  OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/preview/gun_art.bin)
add_library(ExpandedWeaponIcons SHARED src/preview/dllmain.cpp src/preview/art.rc)
target_link_libraries(ExpandedWeaponIcons PRIVATE wp_mod)
set_target_properties(ExpandedWeaponIcons PROPERTIES SUFFIX ".asi" PREFIX "")

# The same mod without the unique guns' own paint, and without the colours and wraps of the shop. All
# have the same file name, so that only one of them can be installed.
foreach(kind IN ITEMS unique colors)
  set_source_files_properties(src/preview/art_no_${kind}.rc PROPERTIES
    OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/preview/gun_art_no_${kind}.bin)
  add_library(ExpandedWeaponIconsNo_${kind} SHARED src/preview/dllmain.cpp src/preview/art_no_${kind}.rc)
  target_link_libraries(ExpandedWeaponIconsNo_${kind} PRIVATE wp_mod)
  set_target_properties(ExpandedWeaponIconsNo_${kind} PROPERTIES SUFFIX ".asi" PREFIX "" OUTPUT_NAME ExpandedWeaponIcons
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/no-${kind}
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/$<CONFIG>/no-${kind})
endforeach()

enable_testing()
add_executable(wp_tests tests/addresses_test.cpp tests/clip_test.cpp tests/entry_check_test.cpp tests/image_test.cpp
  tests/guns_test.cpp tests/ui_scan_test.cpp tests/gun_art_test.cpp tests/paint_test.cpp
  tests/hud_icon_test.cpp tests/wheel_icons_test.cpp tests/hidden_pictures_test.cpp src/preview/art.rc)
target_link_libraries(wp_tests PRIVATE wp_mod GTest::gtest_main)
target_compile_definitions(wp_tests PRIVATE
  WP_NO_UNIQUE_ART="${CMAKE_CURRENT_SOURCE_DIR}/src/preview/gun_art_no_unique.bin"
  WP_NO_COLORS_ART="${CMAKE_CURRENT_SOURCE_DIR}/src/preview/gun_art_no_colors.bin")
include(GoogleTest)
gtest_discover_tests(wp_tests DISCOVERY_MODE PRE_TEST)
