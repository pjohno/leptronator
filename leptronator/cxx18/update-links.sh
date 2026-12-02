#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Check or regenerate the committed symlinks used by the Route A libc++ 18
# modules. Run from an Android 14 AOSP tree where this repository is checked
# out at frameworks/libs/binary_translation:
#
#   leptronator/cxx18/update-links.sh --check     verify every link resolves
#   leptronator/cxx18/update-links.sh --rewrite   recreate links from the tree
#
# The links point into the tree's own clang-r510928 prebuilt and into
# system/libbase and system/libziparchive. Those sources are compiled
# unchanged, only against libc++ 18; nothing outside this directory is
# modified.
set -Eeuo pipefail

HERE=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
TOP=$(cd -- "$HERE/../../../../.." && pwd -P)
CLANG=prebuilts/clang/host/linux-x86/clang-r510928
UP5=../../../../..
UP6=../../../../../..

fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }

[[ -f "$TOP/build/envsetup.sh" && -d "$TOP/system/libbase" ]] \
    || fail "Not inside an AOSP tree at frameworks/libs/binary_translation: $TOP"

want() {  # prints "<link> <target>" for every link that should exist
    printf '%s %s\n' \
        include_site "$UP5/$CLANG/android_libc++/platform_noexcept/x86_64/include/c++/v1" \
        include "$UP5/$CLANG/include/c++/v1" \
        lib "$UP5/$CLANG/android_libc++/platform_noexcept/x86_64/lib" \
        host_include_site "$UP5/$CLANG/include/x86_64-unknown-linux-gnu/c++/v1" \
        host_lib "$UP5/$CLANG/lib/x86_64-unknown-linux-gnu"
    local f
    for f in "$TOP"/system/libbase/*.cpp "$TOP"/system/libbase/*.h; do
        echo "libbase/${f##*/} $UP6/system/libbase/${f##*/}"
    done
    local g
    for g in src include; do
        echo "gtest/$g $UP6/external/googletest/googletest/$g"
        echo "gmock/$g $UP6/external/googletest/googlemock/$g"
    done
    for f in "$TOP"/system/libziparchive/*.cc "$TOP"/system/libziparchive/*.cpp \
             "$TOP"/system/libziparchive/*.h "$TOP"/system/libziparchive/include \
             "$TOP"/system/libziparchive/incfs_support; do
        echo "libziparchive/${f##*/} $UP6/system/libziparchive/${f##*/}"
    done
}

case "${1:-}" in
    --check)
        bad=0
        while read -r link target; do
            if [[ "$(readlink -- "$HERE/$link" 2>/dev/null)" != "$target" || ! -e "$HERE/$link" ]]; then
                echo "missing or wrong: $link -> $target"; bad=1
            fi
        done < <(want)
        while IFS= read -r -d '' l; do
            want | awk '{print $1}' | grep -qx -- "${l#"$HERE"/}" || { echo "unexpected: ${l#"$HERE"/}"; bad=1; }
        done < <(find "$HERE" -type l -print0)
        ((bad == 0)) || fail 'Links differ from this tree; review, then --rewrite'
        echo "OK: $(want | wc -l) links resolve" ;;
    --rewrite)
        find "$HERE" -type l -delete
        while read -r link target; do ln -s -- "$target" "$HERE/$link"; done < <(want)
        echo "Rewrote $(want | wc -l) links; review with git status" ;;
    *) sed -n '4,15p' "$0"; exit 2 ;;
esac
