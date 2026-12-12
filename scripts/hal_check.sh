#!/usr/bin/env sh
# Fails if architecture code leaks into the neutral directories: inline asm,
# arch_impl/ or arch/<arch>/ includes, coprocessor access. Device names are
# fine (drivers/ is where they belong); per-arch subdirectories such as
# klib/<arch>/ are skipped.
#
#   scripts/hal_check.sh <arch>        (from the source root)
set -u

arch=${1:?usage: hal_check.sh <arch>}
dirs="kernel core klib drivers abi/include common/include common/src"
re="__asm__|asm[[:space:]]+volatile|<arch_impl/|arch/$arch/|p15,|mrc |mcr"

hits=$(grep -rnE "$re" $dirs --include='*.c' --include='*.h' --include='*.S' --exclude-dir="$arch")
if [ -n "$hits" ]; then
    echo "  HAL     arch code in neutral dirs:"
    echo "$hits"
    exit 1
fi
echo "  HAL     clean"
