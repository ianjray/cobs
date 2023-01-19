#include "cobs.h"

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

struct test_data {
    uint8_t encoded[1024];
    ssize_t encoded_length;
    uint8_t unencoded[1024];
    ssize_t unencoded_length;
};

static struct test_data test_data_make(void)
{
    struct test_data data;
    memset(data.encoded, 0xca, sizeof(data.encoded));
    data.encoded_length = 0;
    memset(data.unencoded, 0xca, sizeof(data.unencoded));
    data.unencoded_length = 0;
    return data;
}

static void test_cobs_maximum_sizeof(void)
{
    assert(1 == cobs_maximum_sizeof(0));
    assert(2 == cobs_maximum_sizeof(1));
    assert(3 == cobs_maximum_sizeof(2));

    assert(254 == cobs_maximum_sizeof(253));
    assert(255 == cobs_maximum_sizeof(254));
    assert(257 == cobs_maximum_sizeof(255));
    assert(510 == cobs_maximum_sizeof(508));
    assert(512 == cobs_maximum_sizeof(509));

    assert(SSIZE_MAX == cobs_maximum_sizeof(cobs_maximum_input_size()));
    assert(-EOVERFLOW == cobs_maximum_sizeof(cobs_maximum_input_size() + 1));
}

static void test_cobs_encode(void)
{
    struct test_data data = test_data_make();

    assert(-EFAULT == cobs_encode(NULL, 0, NULL, 0));
    assert(-EFAULT == cobs_encode(NULL, 0, data.encoded, sizeof(data.encoded)));
    assert(-EFAULT == cobs_encode(data.unencoded, 0, NULL, 0));
    assert(-EFAULT == cobs_encode(data.unencoded, sizeof(data.unencoded), NULL, 0));
    assert(-EINVAL == cobs_encode(data.unencoded, sizeof(data.unencoded), data.unencoded, sizeof(data.unencoded)));
    assert(-ENOSPC == cobs_encode(data.unencoded, 2, data.encoded, 2));
    assert(-EOVERFLOW == cobs_encode(data.unencoded, cobs_maximum_input_size() + 1, data.encoded, 2));

    {
        uint8_t b[8];
        ssize_t r = cobs_encode(data.unencoded, 0, b, sizeof(b));
        assert(1 == r);
        assert(0x01 == b[0]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x00 };
        ssize_t r = cobs_encode(m, sizeof(m), b, 0);
        assert(-ENOSPC == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x00 };
        ssize_t r = cobs_encode(m, sizeof(m), b, 1);
        assert(-ENOSPC == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x00 };
        ssize_t r = cobs_encode(m, sizeof(m), b, sizeof(b));
        assert(2 == r);
        assert(0x01 == b[0]);
        assert(0x01 == b[1]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x00, 0x00 };
        ssize_t r = cobs_encode(m, sizeof(m), b, sizeof(b));
        assert(3 == r);
        assert(0x01 == b[0]);
        assert(0x01 == b[1]);
        assert(0x01 == b[2]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x11, 0x22, 0x00, 0x33 };
        ssize_t r = cobs_encode(m, sizeof(m), b, sizeof(b));
        assert(5 == r);
        assert(0x03 == b[0]);
        assert(0x11 == b[1]);
        assert(0x22 == b[2]);
        assert(0x02 == b[3]);
        assert(0x33 == b[4]);
    }

    {
        uint8_t src[] = { 0x11, 0x22 };
        uint8_t dst[3];
        assert(-ENOSPC == cobs_encode(src, sizeof(src), dst, 2));
        assert(3 == cobs_encode(src, sizeof(src), dst, 3));
    }
}

static void test_cobs_decode(void)
{
    struct test_data data = test_data_make();

    assert(-EFAULT == cobs_decode(NULL, 0, NULL, 0));
    assert(-EILSEQ == cobs_decode(data.encoded, 0, NULL, 0));
    assert(-EFAULT == cobs_decode(data.encoded, sizeof(data.encoded), NULL, 0));
    assert(-EFAULT == cobs_decode(NULL, 0, data.unencoded, sizeof(data.unencoded)));

    {
        uint8_t b[8];
        uint8_t m[] = { 0x00 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01 };
        ssize_t r = cobs_decode(m, sizeof(m), b, 0);
        assert(0 == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x02 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01, 0x00 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x02, 0x00 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01, 0x01 };
        ssize_t r = cobs_decode(m, sizeof(m), b, 0);
        assert(-ENOSPC == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01, 0x01 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(1 == r);
        assert(0x00 == b[0]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01, 0x01, 0x01 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(2 == r);
        assert(0x00 == b[0]);
        assert(0x00 == b[1]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x01, 0x02, 0x11, 0x01 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(3 == r);
        assert(0x00 == b[0]);
        assert(0x11 == b[1]);
        assert(0x00 == b[2]);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x03, 0x11, 0x00, 0x02, 0x33 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x03, 0x11  };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(-EILSEQ == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x03, 0x11, 0x22, 0x02, 0x33 };
        ssize_t r = cobs_decode(m, sizeof(m), b, 3);
        assert(-ENOSPC == r);
    }
    {
        uint8_t b[8];
        uint8_t m[] = { 0x03, 0x11, 0x22, 0x02, 0x33 };
        ssize_t r = cobs_decode(m, sizeof(m), b, sizeof(b));
        assert(4 == r);
        assert(0x11 == b[0]);
        assert(0x22 == b[1]);
        assert(0x00 == b[2]);
        assert(0x33 == b[3]);
    }

    {
        uint8_t src[] = { 0x02, 0x11, 0x02, 0x22 };
        uint8_t dst[3];
        assert(-ENOSPC == cobs_decode(src, sizeof(src), dst, 2));
        assert(3 == cobs_decode(src, sizeof(src), dst, 3));
    }
}

static void fill(uint8_t *p, uint8_t v, size_t n)
{
    while (n--) {
        *p++ = v;
        v++;
    }
}

static ssize_t roundtrip(struct test_data *data)
{
    data->encoded_length = cobs_encode(data->unencoded, data->unencoded_length, data->encoded, sizeof(data->encoded));
    assert(data->encoded_length >= 0);

    return cobs_decode(data->encoded, (size_t)data->encoded_length, data->unencoded, sizeof(data->unencoded));
}

static void roundtripx(struct test_data *data, uint8_t *m, size_t n)
{
    data->encoded_length = cobs_encode(m, n, data->encoded, sizeof(data->encoded));
    assert(data->encoded_length >= 0);
    assert(cobs_maximum_sizeof(n) >= data->encoded_length);

    data->unencoded_length = cobs_decode(data->encoded, (size_t)data->encoded_length, data->unencoded, sizeof(data->unencoded));
    assert(data->unencoded_length >= 0);
    assert((ssize_t)n == data->unencoded_length);
    assert(0 == memcmp(m, data->unencoded, n));
}

static void test_roundtrip_empty(void)
{
    struct test_data data = test_data_make();
    data.unencoded_length = 0;
    assert(data.unencoded_length == roundtrip(&data));
    assert(1 == data.encoded_length);
    assert(0x01 == data.encoded[0]);
    assert(0 == data.unencoded_length);
}

static void test_roundtrip_1(void)
{
    struct test_data data;
    uint8_t m[1];

    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));

    assert(2 == data.encoded_length);
    assert(0x01 == data.encoded[0]);
    assert(0x01 == data.encoded[1]);

    assert(1 == data.unencoded_length);
    assert(0x00 == data.unencoded[0]);

    fill(m, 1, sizeof(m));
    roundtripx(&data, m, sizeof(m));

    assert(2 == data.encoded_length);
    assert(0x02 == data.encoded[0]);
    assert(0x01 == data.encoded[1]);

    assert(1 == data.unencoded_length);
    assert(0x01 == data.unencoded[0]);
}

static void test_roundtrip_253(void)
{
    struct test_data data;
    uint8_t m[253];
    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));
}

static void test_roundtrip_254(void)
{
    struct test_data data;
    uint8_t m[254];
    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));
}

static void test_roundtrip_255(void)
{
    struct test_data data;
    uint8_t m[255];
    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));
}

static void test_roundtrip_508(void)
{
    struct test_data data;
    uint8_t m[508];
    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));
}

static void test_roundtrip_509(void)
{
    struct test_data data;
    uint8_t m[509];

    fill(m, 0, sizeof(m));
    roundtripx(&data, m, sizeof(m));

    memset(m, 0x42, sizeof(m));
    roundtripx(&data, m, sizeof(m));
}

int main(void)
{
    test_cobs_maximum_sizeof();

    test_cobs_encode();
    test_cobs_decode();

    test_roundtrip_empty();
    test_roundtrip_1();
    test_roundtrip_253();
    test_roundtrip_254();
    test_roundtrip_255();
    test_roundtrip_508();
    test_roundtrip_509();
}
