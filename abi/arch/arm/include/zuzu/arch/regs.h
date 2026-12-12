/**
 * @file
 * @brief ARMv7-A register width and the user register view (TaskRegs).
 */

#ifndef ZUZU_ARCH_ARM_REGS_H
#define ZUZU_ARCH_ARM_REGS_H

#include <stdint.h>

/** @brief One general-purpose register. */
typedef int32_t Register;

/** @brief printf conversion for a Register or an address: 8 upper-case hex digits. Pair with REG_ARG(). */
#define REG_FMT "%08llX"
/** @brief Converts a Register or an address to the argument type REG_FMT expects. */
#define REG_ARG(r) ((unsigned long long)(uint32_t)(r))

/** @brief Number of general-purpose registers in TaskRegs (r0-r12). */
#define ARCH_NUM_GP_REGS 13

/** @brief A task's user registers, as TaskGetRegs() returns and TaskSetRegs() takes them. */
typedef struct {
    Register gp[ARCH_NUM_GP_REGS]; /**< r0-r12. */
    Register sp;                   /**< User sp. */
    Register lr;                   /**< User lr. */
    Register pc;                   /**< Address the task resumes at. */
    Register flags;                /**< CPSR; only ARM_CPSR_USER_BITS can be set. */
} TaskRegs;

#endif // ZUZU_ARCH_ARM_REGS_H
