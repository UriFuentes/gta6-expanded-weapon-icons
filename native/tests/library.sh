#!/usr/bin/env bash
# The finished Linux library in stand-ins for the launchers, and in VISE's real Linux core if its folder is
# given. Usage: library.sh <game_scarlett_master.exe> [folder of VISE's Linux bundle]. Takes about 25 seconds.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."; out=native/tests/build; mkdir -p "$out"; game="$1"; vise="${2:-}"
lib="$PWD/native/dist/expanded-weapon-icons/libexpanded_weapon_icons.so"
flags=(-std=c++20 -O1 -g -fno-pie -no-pie -w -I. -Isrc -Inative/tests)
g++ "${flags[@]}" '-DWP_ART_FILE="src/preview/gun_art.bin"' native/tests/whole_mod.cpp src/preview/gun_art.cpp \
  src/core/shape_path.cpp src/core/clip.cpp native/art_data.cpp -ldl -o "$out/whole_mod" & a=$!
g++ "${flags[@]}" native/tests/vise_core.cpp -ldl -o "$out/vise_core" & b=$!
wait $a; wait $b
names=(pengvin vise); pids=()
timeout 90 "$out/whole_mod" "$lib" "$game" > "$out/pengvin.log" 2>&1 & pids+=($!)
timeout 90 "$out/whole_mod" "$lib" "$game" vise > "$out/vise.log" 2>&1 & pids+=($!)
if [[ -n "$vise" ]]; then
  for how in "" moved; do
    d="$(mktemp -d)"; mkdir "$d/plugins" "$d/scripts"; cp -r "$vise"/{libvise_core.so,vise.ini,profiles} "$d/"; cp "$lib" "$d/plugins/"
    printf "\ngame_tick=fixed\n" >> "$d/vise.ini"  # the stand-in counts no frames
    names+=("real-vise$how"); { timeout 90 unshare -rn "$out/vise_core" "$d" "$game" $how && r=0 || r=$?; grep -E "Expanded|code at|running|idle|plugin" "$d/vise.log"; exit "$r"; } > "$out/real-vise$how.log" 2>&1 & pids+=($!)
  done
fi
r=0; for i in "${!pids[@]}"; do wait "${pids[$i]}" && s=passed || { s=FAILED; r=1; }; echo "$s  ${names[$i]}"; done; exit $r
