#!/usr/bin/env sh
# Fails on includes that cross the kernel/user boundary. The kernel sees abi/,
# common/, klib/ and its own trees; userspace (tests/ here, all of zuzuOS) sees
# abi/, common/ and its own libraries. abi/ and common/ are seen by both, so
# they may name neither side's headers (the libc-shaped names they use, such as
# string.h, are provided by each side). The include paths themselves are
# checked too, so a stray -I cannot hide a leak.
#
#   scripts/sep_check.sh <kernel-flags-file> <user-flags-file>   (from the source root)
#
# Each flags file holds one compiler flag per line, paths relative to the
# source root.
set -u

kflags=${1:?usage: sep_check.sh <kernel-flags-file> <user-flags-file>}
uflags=${2:?usage: sep_check.sh <kernel-flags-file> <user-flags-file>}

kernel_dirs="core drivers kernel klib arch bsp"
user_dirs="tests"
shared_dirs="abi common"
user_ns='#include [<"](ztask|net|fs|dev|util|zgfx)/|#include <zuzu/(zuzu|msg|service|shm_ring|pipe|stdio_core|stdio_redir|tty|sbrk|uptime)\.h>'
libc_ns='#include <(lv_conf|malloc|stdio|ctype|math|inttypes|dirent|termios|syslog|newlib_compat)\.h>'
kernel_ns='#include [<"](core|kernel|drivers|klib|generated|config|arch|arch_impl)/'
scan() { grep -rnE --include='*.c' --include='*.h' --include='*.S' "$@"; }

fail=0
hits=$(scan "$user_ns|$libc_ns" $kernel_dirs)
if [ -n "$hits" ]; then echo "  SEP     kernel includes userspace headers:"; echo "$hits"; fail=1; fi
hits=$(scan "$kernel_ns" $user_dirs)
if [ -n "$hits" ]; then echo "  SEP     userspace includes kernel headers:"; echo "$hits"; fail=1; fi
hits=$(scan "$user_ns|$kernel_ns" $shared_dirs)
if [ -n "$hits" ]; then echo "  SEP     abi/ or common/ includes one side's headers:"; echo "$hits"; fail=1; fi

while IFS= read -r f; do
    case "$f" in -Ilib/*|-Ilib) echo "  SEP     kernel include path has $f"; fail=1;; esac
done < "$kflags"
while IFS= read -r f; do
    case "$f" in
    -I.|-I|-Iklib*|-Iarch*|-Ikernel*|-Icore*|-Idrivers*|-Ibsp*)
        echo "  SEP     user include path has $f"; fail=1;;
    *autoconf.h*)
        echo "  SEP     user flags include the kernel's autoconf.h"; fail=1;;
    esac
done < "$uflags"

[ $fail -eq 0 ] && echo "  SEP     clean"
exit $fail
