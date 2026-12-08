/**
 * @file
 * @brief assert(): quits the program if the condition is false; nothing with NDEBUG.
 */

#ifndef ZCRT_ASSERT_H
#define ZCRT_ASSERT_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef NDEBUG
/** @brief Does nothing; NDEBUG is defined. */
#define assert(cond) ((void)0)
#else
#include <zuzu/zuzu.h>
/** @brief Quits the program with -1 if @p cond is false. */
#define assert(cond)                                                                               \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            Quit(-1);                                                                              \
        }                                                                                          \
    } while (0)
#endif

#ifdef __cplusplus
}
#endif

#endif