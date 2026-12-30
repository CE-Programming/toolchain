#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/sprintf.h>

// Reference values are correctly rounded binary32 acos results.
static const struct { uint32_t input, expected; } cases[] = {
    { 0x00000000UL, 0x3fc90fdbUL },
    { 0x80000000UL, 0x3fc90fdbUL },
    { 0x00000001UL, 0x3fc90fdbUL },
    { 0x80000001UL, 0x3fc90fdbUL },
    { 0x007fffffUL, 0x3fc90fdbUL },
    { 0x807fffffUL, 0x3fc90fdbUL },
    { 0x00800000UL, 0x3fc90fdbUL },
    { 0x80800000UL, 0x3fc90fdbUL },
    { 0x3f800000UL, 0x00000000UL },
    { 0xbf800000UL, 0x40490fdbUL },
    { 0x3f7fffffUL, 0x39b504f3UL },
    { 0xbf7fffffUL, 0x40490a32UL },
    { 0x3f7ffffeUL, 0x3a000000UL },
    { 0xbf7ffffeUL, 0x404907dbUL },
    { 0x3f7ffffdUL, 0x3a1cc471UL },
    { 0xbf7ffffdUL, 0x4049060eUL },
    { 0x3f7ffff9UL, 0x3a6f7751UL },
    { 0xbf7ffff9UL, 0x404900e3UL },
    { 0x3f7ffff1UL, 0x3aaf456fUL },
    { 0xbf7ffff1UL, 0x4048f9f2UL },
    { 0x3f7fffe1UL, 0x3afbf7e2UL },
    { 0xbf7fffe1UL, 0x4048f05cUL },
    { 0x3f7fffc1UL, 0x3b339980UL },
    { 0xbf7fffc1UL, 0x4048e2f4UL },
    { 0x3f7fff81UL, 0x3b7eff8aUL },
    { 0xbf7fff81UL, 0x4048d01bUL },
    { 0x3f7fff01UL, 0x3bb4aa69UL },
    { 0xbf7fff01UL, 0x4048b585UL },
    { 0x3f7ffe01UL, 0x3bffc023UL },
    { 0xbf7ffe01UL, 0x40488ffbUL },
    { 0x3f7ffc01UL, 0x3c34ee8dUL },
    { 0xbf7ffc01UL, 0x40485aecUL },
    { 0x3f000000UL, 0x3f860a92UL },
    { 0xbf000000UL, 0x40060a92UL },
    { 0x3effffffUL, 0x3f860a92UL },
    { 0xbeffffffUL, 0x40060a92UL },
    { 0x3efffffeUL, 0x3f860a92UL },
    { 0xbefffffeUL, 0x40060a91UL },
    { 0x3efffffdUL, 0x3f860a93UL },
    { 0xbefffffdUL, 0x40060a91UL },
    { 0x3efffff9UL, 0x3f860a94UL },
    { 0xbefffff9UL, 0x40060a91UL },
    { 0x3efffff1UL, 0x3f860a96UL },
    { 0xbefffff1UL, 0x40060a90UL },
    { 0x3effffe1UL, 0x3f860a9bUL },
    { 0xbeffffe1UL, 0x40060a8dUL },
    { 0x3effffc1UL, 0x3f860aa4UL },
    { 0xbeffffc1UL, 0x40060a89UL },
    { 0x3effff81UL, 0x3f860ab6UL },
    { 0xbeffff81UL, 0x40060a7fUL },
    { 0x3effff01UL, 0x3f860adbUL },
    { 0xbeffff01UL, 0x40060a6dUL },
    { 0x3efffe01UL, 0x3f860b25UL },
    { 0xbefffe01UL, 0x40060a48UL },
    { 0x3efffc01UL, 0x3f860bb9UL },
    { 0xbefffc01UL, 0x400609feUL },
    { 0x3f000001UL, 0x3f860a91UL },
    { 0xbf000001UL, 0x40060a92UL },
    { 0x3f000002UL, 0x3f860a91UL },
    { 0xbf000002UL, 0x40060a92UL },
    { 0x3f19999aUL, 0x3f6d6338UL },
    { 0xbf19999aUL, 0x400db70dUL },
    { 0x3f666666UL, 0x3ee6ecfeUL },
    { 0xbf666666UL, 0x402c323bUL },
};

static const uint32_t nans[] = {
    0x7fc00000UL, 0xffc00000UL, 0x7fc12345UL, 0xffc12345UL,
    0x7f800001UL, 0xff800001UL, 0x7fa12345UL, 0xffa12345UL
};
static const uint32_t domain[] = {
    0x3f800001UL, 0xbf800001UL, 0x40000000UL, 0xc0000000UL,
    0x7f7fffffUL, 0xff7fffffUL, 0x7f800000UL, 0xff800000UL
};

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

// The volatile input also prevents folding with LTO enabled.
static uint32_t evaluate(uint32_t input, bool use_double)
{
    union { uint32_t u; float f; } value = { input };
    volatile float x = value.f;
    value.f = use_double ? acos(x) : acosf(x);
    return value.u;
}

static int run_test(void)
{
    for (int use_double = 0; use_double < 2; ++use_double) {
        for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
            errno = EIO;
            uint32_t actual = evaluate(cases[i].input, use_double);
            uint32_t expected = cases[i].expected;
            CHECK(errno == EIO);
            CHECK(actual < 0x7f800000UL);
            uint32_t distance = actual > expected ? actual - expected : expected - actual;
            CHECK(distance <= 8);
            if ((cases[i].input & 0x7fffffffUL) == 0x3f800000UL) {
                CHECK(actual == expected);
            }
        }
        for (unsigned i = 0; i < sizeof(nans) / sizeof(*nans); ++i) {
            errno = EIO;
            CHECK(evaluate(nans[i], use_double) == (nans[i] | 0x00400000UL));
            CHECK(errno == EIO);
        }
        for (unsigned i = 0; i < sizeof(domain) / sizeof(*domain); ++i) {
            errno = EIO;
            uint32_t actual = evaluate(domain[i], use_double);
            CHECK((actual & 0x7fffffffUL) > 0x7f800000UL);
            CHECK(errno == EDOM);
        }
    }
    return 0;
}

int main(void)
{
    os_ClrHome();
    int failed = run_test();
    if (failed) {
        char buf[sizeof("Failed test L-8388608")];
        boot_sprintf(buf, "Failed test L%d", failed);
        puts(buf);
    } else {
        puts("All tests passed");
    }
    while (!os_GetCSC()) {}
    return 0;
}
