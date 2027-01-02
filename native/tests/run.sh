#!/usr/bin/env bash
# The author's tests on Linux. Usage: run.sh <game_scarlett_master.exe>
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; root="$(cd "$here/../.." && pwd)"; cd "$root"
out="$here/build"; mkdir -p "$out/t" "$out/o"; cxx="${CXX:-g++}"; export WP_GAME_EXE="$1"
# A copy of the tests with Linux paths and the game's calling convention where its real code is called.
# Left out: the search for a running Windows game, and MemoryView, which only the probe uses.
cp tests/*.h tests/*.cpp "$out/t/"
sed -i -E 's/R"\(C:\\GTAVI[^)]*game_scarlett_master\.exe\)"/static_cast<const char*>(std::getenv("WP_GAME_EXE"))/' "$out"/t/*.cpp
sed -i -E 's/R"\(C:\\GTAVI[^)]*\)"/std::getenv("WP_GAME_EXE")/
  s/fn<(.+) \(\*\)\(/fn<\1 (GAMEAPI *)(/; s/reinterpret_cast<void \(\*\)\(void\*, void\*\)>/reinterpret_cast<void (GAMEAPI *)(void*, void*)>/
  s/^(void\*|void) (fakeAlloc|fakeRealloc|fakeAllocNear|fakeFree)\(/\1 GAMEAPI \2(/
  s/reinterpret_cast<void\*>\(\+\[\]\(void\*, void\* p\) \{ gCaptured = p; \+\+gAttached; \}\)/reinterpret_cast<void*>(\&takePath)/
  s/reinterpret_cast<void\*>\(\+\[\]\(void\*\) -> std::uint8_t \{ return 1; \}\)/reinterpret_cast<void*>(\&yes)/
  s/reinterpret_cast<void\*>\(\+\[\]\(void\*, void\*\) \{\}\)/reinterpret_cast<void*>(\&nothing)/
  s/^int gAttached = 0;/int gAttached = 0;\nvoid GAMEAPI takePath(void*, void* p) { gCaptured = p; ++gAttached; }\nstd::uint8_t GAMEAPI yes(void*) { return 1; }\nvoid GAMEAPI nothing(void*, void*) {}/' "$out/t/paint_test.cpp"
python3 -I - "$out/t/image_test.cpp" <<'P'
import re, sys
s = open(sys.argv[1]).read()
s = re.sub(r'TEST\(Image, FindTitleImageReturnsNothingOnHost\) \{.*?\n\}\n', '', s, flags=re.S)
s = re.sub(r'(?:namespace \{\s*)?(?://[^\n]*\n)*struct Region.*', '', s, flags=re.S)
open(sys.argv[1], 'w').write(s)
P
common=(src/core/shape_path.cpp src/core/clip.cpp src/game/{widgets,image,guns}.cpp src/preview/{gun_art,hidden_pictures,paint,picture_cover,hud_icon,wheel_icons}.cpp native/{host,memory_guard,art_data}.cpp native/tests/main.cpp)
logic=("$out"/t/{addresses,clip,entry_check,image,guns,gun_art,hud_icon,wheel_icons,hidden_pictures}_test.cpp)
flags=(-std=c++20 -O1 -fno-pie -w -I. -Isrc -Inative/tests/shim -I"$out/t" '-DWP_ART_FILE="src/preview/gun_art.bin"' '-DWP_NO_UNIQUE_ART="src/preview/gun_art_no_unique.bin"' '-DWP_NO_COLORS_ART="src/preview/gun_art_no_colors.bin"')
read -r -a san <<< "${SAN:-}"
pids=(); lo=(); po=()
compile() { while (( $(jobs -rp | wc -l) >= 8 )); do sleep 0.05; done; "$cxx" "$@" & pids+=($!); }
# The fakes of the logic tests are plain functions; the paint test calls the game's real code.
for s in "${common[@]}" "${logic[@]}"; do o="$out/o/l_$(basename "$s").o"; lo+=("$o"); compile "${flags[@]}" -DGAMEAPI= "${san[@]}" -c "$s" -o "$o"; done
for s in "${common[@]}" "$out/t/paint_test.cpp"; do o="$out/o/p_$(basename "$s").o"; po+=("$o"); compile "${flags[@]}" -c "$s" -o "$o"; done
for p in "${pids[@]}"; do wait "$p"; done
"$cxx" -no-pie "${san[@]}" "${lo[@]}" -lgtest -o "$out/logic" & a=$!
"$cxx" -no-pie "${po[@]}" -lgtest -o "$out/paint" & b=$!
wait $a; wait $b
# GunArtFile needs the art of the other two files of a release too.
skip=(); [[ -s src/preview/gun_art_no_unique.bin && -s src/preview/gun_art_no_colors.bin ]] || { skip=(--gtest_filter=-GunArtFile.No*); echo "no gun_art_no_unique.bin or gun_art_no_colors.bin: their tests are left out"; }
"$out/logic" "${skip[@]}" > "$out/logic.log" 2>&1 & a=$!
"$out/paint" > "$out/paint.log" 2>&1 & b=$!
r=0; wait $a || r=1; wait $b || r=1
grep -vE '^\[ +(RUN|OK) ' "$out/logic.log"; grep -vE '^\[ +RUN ' "$out/paint.log"; exit $r
