#!/usr/bin/env sh
# Capture or compare a per-board build baseline: the raw kernel image and its
# symbol table. zuzu.img carries no DWARF, so it survives debug-info churn and
# stays a tight invariant on what actually boots across a build-system change.
#
#   scripts/baseline.sh save     [preset...]
#   scripts/baseline.sh check    [preset...]
#
# Presets default to every configure preset (cmake --list-presets).
set -eu

DIR=${BASELINE_DIR:-.baseline}

export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1700000000}

cmd=${1:-check}
shift 2>/dev/null || true
presets=${*:-}
[ -n "$presets" ] || presets=$(cmake --list-presets=configure | sed -n 's/^ *"\([^"]*\)".*/\1/p')

fail=0

for p in $presets; do
    cmake --preset "$p" >/dev/null
    cmake --build --preset "$p" --target img >/dev/null
    img=build/$p/zuzu.img
    elf=build/$p/zuzu.elf
    nm=$(sed -n 's/^CMAKE_NM:FILEPATH=//p' "build/$p/CMakeCache.txt")
    case "$cmd" in
    save)
        mkdir -p "$DIR"
        cp "$img" "$DIR/$p.img"
        "$nm" --defined-only -n "$elf" | awk '{print $1, $3}' > "$DIR/$p.nm"
        echo "  SAVE    $p  ($(wc -c < "$DIR/$p.img" | tr -d ' ') bytes)"
        ;;
    check)
        if [ ! -f "$DIR/$p.img" ]; then
            echo "  MISS    $p  no baseline; run: scripts/baseline.sh save"
            fail=1
            continue
        fi
        if cmp -s "$img" "$DIR/$p.img"; then
            echo "  OK      $p  img identical"
        else
            echo "  DIFF    $p  img DIFFERS from baseline"
            fail=1
        fi
        "$nm" --defined-only -n "$elf" | awk '{print $1, $3}' > "$DIR/$p.nm.new"
        if ! diff -q "$DIR/$p.nm" "$DIR/$p.nm.new" >/dev/null; then
            echo "  DIFF    $p  symbols differ:"
            diff "$DIR/$p.nm" "$DIR/$p.nm.new" | head -20
            fail=1
        fi
        rm -f "$DIR/$p.nm.new"
        ;;
    *)
        echo "usage: $0 {save|check} [preset...]" >&2
        exit 2
        ;;
    esac
done

exit $fail
