#!/bin/sh
# Builds the ray tracing spike and Laigter, exports a map once and opens it. Linux.
#
#   misc/rtspike/run.sh <game folder> [map] [viewer options]
#
# Everything lands in build/rtspike (or $RTSPIKE_BUILD). The scene holds game data: never commit it.
set -eu

[ $# -ge 1 ] || { echo "usage: $0 <game folder> [map] [viewer options]" >&2; exit 2; }
game=$1
shift
map=mp_carentan
case ${1:-} in
	''|-*) ;;
	*) map=$1; shift ;;
esac

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
build=${RTSPIKE_BUILD:-$root/build/rtspike}

qmake=$(command -v qmake6 || command -v qmake-qt6 || true)
for tool in git cmake make cc c++ python3; do
	command -v "$tool" >/dev/null || qmake=
done
if [ -z "$qmake" ]; then
	echo "Needs a C and C++ compiler, make, cmake, python3, SDL2 and Qt 6. Install them with:" >&2
	echo "  Arch, CachyOS:  sudo pacman -S --needed base-devel git cmake python sdl2-compat qt6-base qt6-tools" >&2
	echo "  Debian, Ubuntu: sudo apt install build-essential git cmake python3 libsdl2-dev qt6-base-dev qt6-tools-dev qt6-tools-dev-tools" >&2
	exit 1
fi

cmake -S "$here" -B "$build/viewer" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build/viewer" --parallel

python3 "$here/make_laigter.py" "$build/laigter"

scene=$build/$map.rts
# export again when the exporter or its settings are newer than the scene
if [ ! -f "$scene" ] || [ -n "$(find "$here/export_scene.py" "$here/laigter.preset" -newer "$scene")" ]; then
	python3 "$here/export_scene.py" --data "$game" --laigter "$build/laigter/laigter" "$map" "$scene.part"
	mv "$scene.part" "$scene"
fi

exec "$build/viewer/rtspike" "$scene" "$@"
