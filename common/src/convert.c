/**
 * @file
 * @brief Number and string conversion.
 */

#include "convert.h"
#include "stddef.h"

/**
 * @brief Tells whether a character is a decimal digit.
 *
 * @param[in] c Character.
 * @return Non-zero for '0'-'9'.
 */
static inline int is_digit(char c) { return (c >= '0' && c <= '9'); }

/**
 * @brief Tells whether a character is a hexadecimal digit.
 *
 * @param[in] c Character.
 * @return Non-zero for 0-9, a-f and A-F.
 */
static inline int is_hex(char c)
{
    return ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'));
}

int atoh(const char *str)
{
    int value = 0;
    char is_negative = 0;
    while (*str == ' ' || *str == '\t' || *str == '\n')
        str++;
    if (*str == '-') {
        is_negative = 1; // 2's complement will be applied if is_negative is 1.
        str++;
    } else if (*str == '+') {
        is_negative = 0;
        str++;
    }

    while (is_hex(*str)) { // omitted null termination because this also covers that case
        if (is_digit(*str)) {
            value = value * 16 + (*str - '0');

        } else if (*str >= 'a' && *str <= 'f') {
            value = value * 16 + (*str - 'a' + 10);
        } else if (*str >= 'A' && *str <= 'F') {
            value = value * 16 + (*str - 'A' + 10);
        }
        str++;
    }

    return is_negative ? -value : value;
}

/**
 * @brief Converts a decimal string to an integer.
 *
 * Skips leading whitespace, accepts a sign, and stops at the first non-digit. No overflow check.
 *
 * @param[in] str The null-terminated string.
 * @return The converted value.
 */
int atoi(const char *str)
{
    int value = 0;
    char is_negative = 0;
    while (*str == ' ' || *str == '\t' || *str == '\n')
        str++;
    if (*str == '-') {
        is_negative = 1; // 2's complement will be applied if is_negative is 1.
        str++;
    } else if (*str == '+') {
        is_negative = 0;
        str++;
    }

    while (is_digit(*str)) { // omitted null termination because this also covers that case
        value = value * 10 + (*str++ - '0'); // Strip digit,
    }

    return is_negative ? -value : value;
}

char *itoa(int value, char *str, unsigned int base)
{
    char *result = str;

    if (value == 0) {
        *str++ = '0';
        *str = '\0';
        return result;
    }

    if (value < 0) {
        *str = '-';
        str++;
        value = -value;
    }

    char bfr[32];
    char *buffer = bfr;

    while (value) {
        int digit = value % base;
        if (digit < 10) {
            *buffer++ = '0' + digit; // extract digits for systems lesser than 10 as a base
        } else {
            *buffer++ = 'a' + (digit - 10); // extract digits for systems more than 10 as a base
        }
        value /= base;
    }

    // invert that section of buffer into the string because this was a mess
    buffer--; // now points to last digit
    while (buffer >= bfr) {
        *str++ = *buffer;
        buffer--;
    }

    *str = '\0';
    return result;
}

char *utoa(unsigned int value, char *str, unsigned int base)
{
    char *result = str;

    if (value == 0) {
        *str++ = '0';
        *str = '\0';
        return result;
    }

    char bfr[32];
    char *buffer = bfr;

    while (value) {
        int digit = value % base;
        if (digit < 10) {
            *buffer++ = '0' + digit; // extract digits for systems lesser than 10 as a base
        } else {
            *buffer++ = 'a' + (digit - 10); // extract digits for systems more than 10 as a base
        }
        value /= base;
    }

    // invert that section of buffer into the string because this was a mess
    buffer--; // now points to last digit
    while (buffer >= bfr) {
        *str++ = *buffer;
        buffer--;
    }

    *str = '\0';
    return result;
}