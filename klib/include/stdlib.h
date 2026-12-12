/**
 * @file
 * @brief The kernel's share of stdlib: binary search.
 */

#ifndef KLIB_STDLIB_H
#define KLIB_STDLIB_H

#include <stddef.h>

/**
 * @brief Performs a binary search on a sorted array.
 *
 * @param[in] key    Pointer to the key to search for.
 * @param[in] base   Pointer to the first element of the sorted array.
 * @param[in] nmemb  Number of elements in the array.
 * @param[in] size   Size of each element in bytes.
 * @param[in] compar Compares the key (first argument) with an element (second), as for qsort().
 * @return Pointer to the matching element in the array, or NULL if the key is not found.
 */
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *));

#endif /* KLIB_STDLIB_H */
