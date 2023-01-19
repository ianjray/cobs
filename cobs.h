#ifndef LIBCOBS_COBS_H_
#define LIBCOBS_COBS_H_

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/// @return The maximum value of unencoded length arguments in this API.
/// @see cobs_maximum_sizeof.
/// @see cobs_encode.
size_t cobs_maximum_input_size(void);

/// Get maximum encoded size for data of given length.
/// @return The maximum number of bytes required to encode data of given length, negative errno otherwise.
///   - EOVERFLOW: source length too big.
ssize_t cobs_maximum_sizeof(size_t length);

/// Encode @c src using consistent overhead byte stuffing.
/// @return Number of bytes written to @c dst on success, negative errno otherwise.
///   - EFAULT: NULL pointer argument.
///   - EINVAL: src == dst.
///   - ENOSPC: destination capacity too small.
///   - EOVERFLOW: source length too big.
/// @note @c src and @c dst must not overlap; in-place encoding is not supported.
/// @note Memory ownership: Caller retains ownership of all pointers.
ssize_t cobs_encode(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstcap);

/// Decode byte stuffed @c src.
/// @return Number of bytes written to @c dst on success, negative errno otherwise.
///   - EFAULT: NULL pointer argument.
///   - EILSEQ: empty source length, or invalid encoding.
///   - ENOSPC: destination capacity too small.
/// @note @c src and @c dst may refer to the same buffer (in-place decoding).
/// @note Memory ownership: Caller retains ownership of all pointers.
ssize_t cobs_decode(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstcap);

#endif
