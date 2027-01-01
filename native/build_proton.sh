#!/usr/bin/env bash
# Builds the .asi for launchers that run through Proton or Wine, on Linux, into native/dist.
# Needs clang, lld and llvm, and Microsoft's CRT and SDK files as cargo-xwin or xwin unpacks them
# (their license applies): WIN_SDK=<folder with crt/ and sdk/>.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; cd "$here/.."
sdk="${WIN_SDK:-$HOME/.cache/cargo-xwin/xwin}"; out=native/build/win; dist=native/dist/expanded-weapon-icons
[[ -d "$sdk/crt" ]] || { echo "error: no Microsoft files in $sdk; set WIN_SDK" >&2; exit 1; }
[[ -s src/preview/gun_art.bin ]] || { echo "error: src/preview/gun_art.bin is missing" >&2; exit 1; }
mkdir -p "$out" "$dist"
flags=(--target=x86_64-pc-windows-msvc /nologo /c /O2 /MT /EHsc /std:c++20 /W4 /permissive- /utf-8
       /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DNDEBUG /Isrc /imsvc "$sdk/crt/include" /imsvc "$sdk/sdk/include/ucrt"
       /imsvc "$sdk/sdk/include/um" /imsvc "$sdk/sdk/include/shared")
sources=(src/core/shape_path src/game/{widgets,safe_mem,image,memory_view,guns,ui_scan,mod} src/plugin/log
         src/preview/{art_data,gun_art,hidden_pictures,paint,picture_cover,hud_icon,wheel_icons,preview,dllmain})
objs=(); pids=()
for s in "${sources[@]}"; do
  o="$out/$(basename "$s").obj"; objs+=("$o"); clang-cl "${flags[@]}" "$s.cpp" "/Fo$o" & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
llvm-rc /I src/preview /FO "$out/art.res" src/preview/art.rc
lld-link /nologo /dll "/out:$dist/ExpandedWeaponIcons.asi" /noimplib /Brepro /opt:ref /opt:icf "${objs[@]}" "$out/art.res" \
  "/libpath:$sdk/crt/lib/x86_64" "/libpath:$sdk/sdk/lib/um/x86_64" "/libpath:$sdk/sdk/lib/ucrt/x86_64" user32.lib kernel32.lib
chmod 644 "$dist/ExpandedWeaponIcons.asi"
echo "Built $dist/ExpandedWeaponIcons.asi"
