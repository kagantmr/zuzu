/**
 * @file init.c
 * @brief Minimal root service for kernel smoke tests: logs a marker and sleeps.
 *
 * Uses the kernel ABI only. The marker goes out through SVC_LOG, which the kernel
 * implements only in debug builds.
 */

#include <zuzu/arch/svc.h>
#include <zuzu/svc_nums.h>
#include <zuzu/types.h>

/** @brief Line the smoke test waits for. */
static const char marker[] = "zuzu init: up";

/** @brief Entry point; the kernel starts the root service here. */
void _start(void) __attribute__((noreturn));

void _start(void)
{
    ArchInvokeSvc(SVC_LOG, (Register)(VirtAddr)marker, (Register)(sizeof(marker) - 1), 0, 0);
    for (;;)
        ArchInvokeSvc(SVC_SLEEP, (Register)1000, 0, 0, 0);
}
