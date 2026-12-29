#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/real.h>
#include <ti/screen.h>
#include <ti/sprintf.h>
#include <ti/vars.h>

static bool check_name(uint8_t type, const char *name, const void *value, size_t length)
{
    // Use existing variables read-only and remove only those created here.
    void *entry;
    bool created = !os_ChkFindSym(type, name, &entry, NULL);
    if (created && ti_SetVar(type, name, value)) return false;

    ti_var_t handle = ti_OpenVar(name, "r", type);
    bool passed = false;
    if (handle) {
        // Leave room for the old code's erroneous copy even for Str2 (0xAA).
        static unsigned char actual[257];
        memset(actual, 0xCC, sizeof(actual));
        ti_GetName((char *)actual, handle);
        passed = !memcmp(actual, name, length) && actual[length] == 0 &&
                 actual[length + 1] == 0xCC;
        ti_Close(handle);
    }
    if (created) ti_DeleteVar(name, type);
    return passed;
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int run_test(void)
{
    real_t real = os_Int24ToReal(7);
    string_t str = { 1, { 'X' } };
    matrix_t matrix = { 1, 1, { real } };
    list_t list = { 1, { real } };
    var_t appvar = { 1, { 0 } };

    // Check every public scalar, matrix, string and Y-function name.
    // These are VAT fields, so compare all three bytes, including zero padding.
    for (unsigned token = 0x41; token <= 0x5B; ++token) {
        const char name[4] = { token, 0, 0, 0 };
        CHECK(check_name(OS_TYPE_REAL, name, &real, 3));
    }
    equ_t equ = { 1, { '1' } };
    for (unsigned index = 0; index < 10; ++index) {
        const char mat_name[4] = { 0x5C, index, 0, 0 };
        const char str_name[4] = { 0xAA, index, 0, 0 };
        const char equ_name[4] = { 0x5E, 0x10 + index, 0, 0 };
        CHECK(check_name(OS_TYPE_MATRIX, mat_name, &matrix, 3));
        CHECK(check_name(OS_TYPE_STR, str_name, &str, 3));
        CHECK(check_name(OS_TYPE_EQU, equ_name, &equ, 3));
    }

    // The list field includes a trailing byte. AppVar names can use all eight.
    CHECK(check_name(OS_TYPE_REAL_LIST, "\x5D" "FNAME\0", &list, 7));
    CHECK(check_name(OS_TYPE_APPVAR, "VATNAME8", &appvar, 8));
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
