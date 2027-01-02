#!/usr/bin/env bash
# Builds the native Linux version into native/dist/expanded-weapon-icons.
# Needs src/preview/gun_art.bin: native/extract_art.py takes it out of the released .asi.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/.." && pwd)"
out="$here/build"; dist="$here/dist/expanded-weapon-icons"; cxx="${CXX:-g++}"
[[ -s "$root/src/preview/gun_art.bin" ]] || { echo "error: src/preview/gun_art.bin is missing" >&2; exit 1; }
mkdir -p "$out"
flags=(-std=c++20 -O2 -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra -U_FORTIFY_SOURCE
       -I"$root" -I"$root/src" "-ffile-prefix-map=$root/=")
"$cxx" --version | grep -q clang || flags+=(-fno-gnu-unique)
sources=(src/core/shape_path.cpp src/core/clip.cpp src/game/{widgets,image,guns}.cpp
         src/preview/{gun_art,hidden_pictures,paint,picture_cover,hud_icon,wheel_icons,preview}.cpp
         native/{host,entry_pengvin,entry_vise,memory_guard,find_image,art_data}.cpp)
objs=(); pids=()
cd "$root"  # so that the art file's path has no spaces or quotes in it
for s in "${sources[@]}"; do
  o="$out/$(basename "${s%.cpp}").o"; objs+=("$o")
  "$cxx" "${flags[@]}" '-DWP_ART_FILE="src/preview/gun_art.bin"' -c "$s" -o "$o" & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
printf '{ global: pengvin_mod_entry; vise_plugin_init; vise_plugin_shutdown; local: *; };\n' > "$out/exports.map"
rm -rf "$dist"; mkdir -p "$dist"
"$cxx" -shared -o "$dist/libexpanded_weapon_icons.so" "${objs[@]}" -Wl,-z,defs -Wl,-z,relro -Wl,-z,nodelete -Wl,--as-needed \
  -Wl,--version-script="$out/exports.map"
strip --strip-unneeded "$dist/libexpanded_weapon_icons.so"
cp "$here/mod.toml" "$dist/"; cp "$root/LICENSE" "$here/README.md" "$here/INSTALL.txt" "$dist/"; mkdir "$dist/images"; cp "$root/docs/preview.png" "$dist/images/"
[[ "$(nm -D --defined-only "$dist/libexpanded_weapon_icons.so" | awk '{print $3}' | sort | xargs)" == "pengvin_mod_entry vise_plugin_init vise_plugin_shutdown" ]] ||
  { echo "error: the library must export only the launchers' entry points" >&2; exit 1; }
echo "Built $dist"
