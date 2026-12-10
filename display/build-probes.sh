#!/usr/bin/env bash
# Local experimental reference. AI-generated; not for submission to Wine.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: WINE_TARGET_CC=clang $0 WINE_SOURCE WINE_BUILD" >&2
    exit 2
fi
probe_root=$(cd "$(dirname "$0")" && pwd)
wine_source=$(cd "$1" && pwd)
wine_build=$(cd "$2" && pwd)
target_cc=${WINE_TARGET_CC:-clang}

# Use the compiler and matching headers/libraries from the Wine build under test.
# This follows the original tested command; this portable wrapper was not rerun.
for probe in persistent-display-probe monitor-probe; do
    "$wine_build/tools/winegcc/winegcc" \
        --wine-objdir "$wine_build" --cc-cmd="$target_cc" \
        -b x86_64-windows -mconsole -Wl,--wine-builtin \
        -I"$wine_build/include" -I"$wine_source/include" \
        -I"$wine_source/include/msvcrt" -D_UCRT \
        -o "$probe_root/$probe.exe" "$probe_root/$probe.c" -luser32 \
        "$wine_build/libs/winecrt0/x86_64-windows/libwinecrt0.a" \
        "$wine_build/libs/compiler-rt/x86_64-windows/libcompiler-rt.a" \
        "$wine_build/dlls/ucrtbase/x86_64-windows/libucrtbase.a" \
        "$wine_build/dlls/kernel32/x86_64-windows/libkernel32.a" \
        "$wine_build/dlls/ntdll/x86_64-windows/libntdll.a"
done
