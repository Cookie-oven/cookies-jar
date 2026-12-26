#!/bin/sh
# Builds diverkit.dll with HellForge's pinned Zig (0.17.0) and its flags (-Wall -Werror -Wno-unused-parameter, -O2,
# stripped), linking only kernel32 and user32 as HellForge's own build does. Usage: ./build.sh <HellForge app/sdk folder>
set -e
SDK=${1:-/mnt/user-data/uploads/HellForge/app/sdk}
OUT=${OUT:-diverkit.dll}
python3 -m ziglang cc -std=c11 -target x86_64-windows-gnu -shared -O2 -Wall -Werror -Wno-unused-parameter -s \
  -I"$SDK" src/*.c -o "$OUT"
ls -l "$OUT"
