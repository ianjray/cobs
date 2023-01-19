#include "cobs.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/// Maximum offset value.
#define COBS_OFFSET_MAX 255

/// Maximum run length of non-NUL bytes.
#define COBS_MAX_RUN_LENGTH (COBS_OFFSET_MAX - 1)

size_t cobs_maximum_input_size(void)
{
    size_t max = (size_t)SSIZE_MAX;
    return max - max / COBS_OFFSET_MAX - 1;
}

ssize_t cobs_maximum_sizeof(size_t length)
{
    if (length == 0) {
        return 1;
    }

    if (length > cobs_maximum_input_size()) {
        return -EOVERFLOW;
    }

    /* Fixed overhead of one, for the initial byte.
     * Additional overhead of one byte for every COBS_MAX_RUN_LENGTH non-NUL bytes. */
    return 1 + length + (length - 1) / COBS_MAX_RUN_LENGTH;
}

ssize_t cobs_encode(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstcap)
{
    size_t n = 0;
    uint8_t *z;
    size_t offset;
    bool zero;

    if (!src) {
        return -EFAULT;
    }

    if (srclen > cobs_maximum_input_size()) {
        return -EOVERFLOW;
    }

    if (!dst) {
        return -EFAULT;
    }

    if (src == dst) {
        return -EINVAL;
    }

    for (;;) {
        if (!dstcap) {
            return -ENOSPC;
        }

        z = dst++;
        n++;
        dstcap--;

        zero = false;

        for (offset = 1; offset < COBS_OFFSET_MAX; offset++) {
            if (!srclen) {
                break;
            }

            if (!*src) {
                src++;
                srclen--;
                // Track whether the inner loop consumed a zero.
                // If it did, and that zero was the final input byte, the outer loop must still emit the code byte for the empty block that follows it.
                zero = true;
                break;
            }

            if (!dstcap) {
                return -ENOSPC;
            }

            *dst++ = *src++;
            n++;
            dstcap--;
            srclen--;
        }

        *z = (uint8_t)offset;

        if (!srclen && !zero) {
            break;
        }
    }

    return n;
}

ssize_t cobs_decode(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstcap)
{
    size_t n = 0;
    bool z = false;

    if (!src) {
        return -EFAULT;
    }

    if (!srclen) {
        return -EILSEQ;
    }

    if (!dst) {
        return -EFAULT;
    }

    while (srclen) {
        /* A COBS code octet c translates into instructions:
         * - 00:    ERROR;
         * - 01–FE: Z?ZERO:NA; COPY(c-1); Z=1;
         * - FF:    Z?ZERO:NA; COPY(c-1); Z=0; */

        uint8_t code = *src++;
        srclen--;

        if (!code) {
            return -EILSEQ; /* Embedded NUL. */
        }

        size_t remaining = code - 1;

        if (srclen < remaining) {
            return -EILSEQ; /* Truncated. */
        }

        size_t needed = remaining + (z ? 1 : 0);

        if (dstcap < needed) {
            return -ENOSPC; /* Insufficient space. */
        }

        if (z) {
            *dst++ = 0;
            dstcap--;
            n++;
        }

        z = code != 0xff;

        srclen -= remaining;

        dstcap -= remaining;
        n += remaining;

        while (remaining--) {
            if (!(*dst++ = *src++)) {
                return -EILSEQ; /* Embedded NUL. */
            }
        }
    }

    return n;
}
