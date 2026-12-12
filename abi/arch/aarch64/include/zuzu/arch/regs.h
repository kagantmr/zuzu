/**
 * @file
 * @brief AArch64 register width and the user register view (TaskRegs).
 */

#ifndef ZUZU_ARCH_AARCH64_REGS_H
#define ZUZU_ARCH_AARCH64_REGS_H

#include <stdint.h>

/** @brief One general-purpose register. */
typedef int64_t Register;

/** @brief printf conversion for a Register or an address: 16 upper-case hex digits. Pair with
 * REG_ARG(). */
#define REG_FMT "%016llX"
/** @brief Converts a Register or an address to the argument type REG_FMT expects. */
#define REG_ARG(r) ((unsigned long long)(uint64_t)(r))

/** @brief Number of general-purpose registers in TaskRegs (x0-x30). */
#define ARCH_NUM_GP_REGS 31

/** @brief A task's user registers, as TaskGetRegs() returns and TaskSetRegs() takes them. */
typedef struct {
    Register gp[ARCH_NUM_GP_REGS]; /**< x0-x30. */
    Register sp;                   /**< User sp. */
    Register lr;                   /**< User lr; the same as gp[30]. */
    Register pc;                   /**< Address the task resumes at. */
    Register flags;                /**< SPSR; only AARCH64_SPSR_USER_BITS can be set. */
} TaskRegs;

#endif // ZUZU_ARCH_AARCH64_REGS_H
