#!/bin/sh
# Build Tinderbox without make: sh build.sh [cc] -> build/tinderbox
set -e
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
CC=${1:-${CC:-cc}}
CFLAGS=${CFLAGS:--O2 -g}
mkdir -p "$root/build"
objs=
for c in "$root"/src/*.c; do
    o="$root/build/$(basename "$c" .c).o"
    $CC -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -ffp-contract=off $CFLAGS -c "$c" -o "$o"
    objs="$objs $o"
done
$CC $CFLAGS -o "$root/build/tinderbox" $objs
echo "built $root/build/tinderbox"
