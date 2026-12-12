/**
 * @file
 * @brief Kernel assert(): panics with the condition, file and line; nothing with NDEBUG.
 */

#ifndef KLIB_ASSERT_H
#define KLIB_ASSERT_H

#ifdef NDEBUG
/** @brief Does nothing; NDEBUG is defined. */
#define assert(cond) ((void)0)
#else
#include <core/panic.h>
/** @brief Panics with the condition, file and line if @p cond is false. */
#define assert(cond)                                                                               \
    do {                                                                                           \
        if (!(cond))                                                                               \
            panic("Assertion failed: %s (%s:%d)", #cond, __FILE__, __LINE__);                      \
    } while (0)
#endif

#endif /* KLIB_ASSERT_H */
