#!/bin/bash
# The hotbar with a made-up game: both versions of the game's strip and its keys, what is put away and taken out, and its menu drawn to build-test/screen/*.png
set -e; cd "$(dirname "$0")/../.."; mkdir -p build-test/screen/o
F="-std=c++20 -O1 -g -w -Itest/screen -Ithird_party/imgui -Ithird_party/modloader -DIMGUI_USER_CONFIG=\"imconfig_game.h\""
pids=(); objects=(); for f in third_party/imgui/*.cpp src/hand/*.cpp src/{hotbar,icons,stash}.cpp src/game/belt.cpp test/screen/screen.cpp; do
  o=build-test/screen/o/$(echo "${f%.cpp}" | tr / _).o; objects+=("$o"); if [[ "$f" -nt "$o" || $f != third_party/* ]]; then g++ $F -include test/screen/windows.h -c "$f" -o "$o" & pids+=($!); fi; done
for p in "${pids[@]}"; do wait "$p"; done; g++ "${objects[@]}" -o build-test/screen/screen; bad=0; build-test/screen/screen || bad=1
python3 - <<'P'
import glob, zlib, struct
for f in glob.glob('build-test/screen/*.ppm'):
    d = open(f, 'rb').read(); head, rest = d.split(b'\n', 1); w, h = map(int, head.split()[1:3])
    raw = b''.join(b'\0' + rest[y * w * 3:(y + 1) * w * 3] for y in range(h)); c = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
    open(f[:-3] + 'png', 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw, 6)) + c(b'IEND', b''))
P
ls build-test/screen/*.png; exit $bad
