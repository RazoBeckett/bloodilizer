#!/bin/sh
set -eu
cd "$(dirname "$0")"
export SDL_VIDEODRIVER=x11
if [ native/rhythm.h -nt build/blodilizer ] || [ ! -x build/blodilizer ] || [ main.blood -nt build/blodilizer ] || [ native/host.c -nt build/blodilizer ] || [ package.blood -nt build/blodilizer ]; then
    blood build -o build/blodilizer
fi
exec ./build/blodilizer "$@"
