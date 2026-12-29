#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/real.h>
#include <ti/screen.h>
#include <ti/sprintf.h>
#include <ti/vars.h>

static const char names[][9] = { "VAT165A", "VAT165B", "VAT165C" };
static ti_var_t first, second, target;

static bool check_slot4(void)
{
    char name[9];
    ti_GetName(name, second);
    return !strcmp(name, names[1]);
}

static bool check_data(ti_var_t handle, const void *value, size_t size)
{
    // At offset zero FileIOC skips the first two bytes of the variable.
    const uint8_t *data = ti_GetDataPtr(handle);
    return data && !memcmp(data - 2, value, size);
}

static bool check_archive(uint8_t type, const char *name, const void *value, size_t size)
{
    void *entry;
    if (os_ChkFindSym(type, name, &entry, NULL) || ti_SetVar(type, name, value)) {
        return false;
    }

    ti_var_t handle = ti_OpenVar(name, "r", type);
    bool passed = handle && ti_ArchiveHasRoomVar(handle) &&
                  ti_SetArchiveStatus(true, handle) && ti_IsArchived(handle) &&
                  check_data(handle, value, size);
    if (handle) ti_Close(handle);

    // Reopening an archived variable also needs to skip its record header.
    if (passed) {
        handle = ti_OpenVar(name, "r", type);
        passed = handle && ti_IsArchived(handle) && check_data(handle, value, size) &&
                 ti_SetArchiveStatus(false, handle) && !ti_IsArchived(handle) &&
                 check_data(handle, value, size);
        if (handle) ti_Close(handle);
    }
    ti_DeleteVar(name, type);
    return passed;
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int run_test(void)
{
    real_t real = os_Int24ToReal(7);
    matrix_t matrix = { 1, 1, { real } };
    string_t str = { 1, { 'X' } };
    list_t list = { 1, { real } };

    CHECK(check_archive(OS_TYPE_MATRIX, OS_VAR_MAT_J, &matrix, sizeof matrix));
    CHECK(check_archive(OS_TYPE_STR, OS_VAR_STR8, &str, sizeof str));
    CHECK(check_archive(OS_TYPE_REAL, OS_VAR_Q, &real, sizeof real));
    CHECK(check_archive(OS_TYPE_REAL_LIST, "\x5D" "FARCH", &list, sizeof list));

    // Start with an archived AppVar so r+ exercises the unarchive path.
    target = ti_Open(names[2], "w");
    CHECK(target && ti_PutC('C', target) == 'C');
    CHECK(ti_SetArchiveStatus(true, target) && ti_IsArchived(target));
    CHECK(ti_Close(target));
    target = 0;

    // Handles are allocated from 5 down. Moving another AppVar between
    // RAM and archive must leave slot 4 pointing to its own VAT entry.
    first = ti_Open(names[0], "w");
    second = ti_Open(names[1], "w");
    CHECK(first == 5 && second == 4 && check_slot4());

    const char *modes[] = { "r+", "a+" };
    for (int i = 0; i < 2; ++i) {
        target = ti_Open(names[2], modes[i]);
        CHECK(target == 3 && !ti_IsArchived(target));
        CHECK(check_slot4());
        CHECK(ti_SetArchiveStatus(true, target) && ti_IsArchived(target));
        CHECK(check_slot4());
        CHECK(ti_Close(target));
    }

    target = ti_Open(names[2], "r");
    CHECK(target == 3 && ti_IsArchived(target) && check_slot4());
    CHECK(ti_SetArchiveStatus(false, target) && !ti_IsArchived(target));
    CHECK(check_slot4());
    return 0;
}

int main(void)
{
    os_ClrHome();
    for (int i = 0; i < 3; ++i) {
        ti_var_t existing = ti_Open(names[i], "r");
        if (existing) {
            ti_Close(existing);
            puts("Test AppVar already exists");
            while (!os_GetCSC());
            return 1;
        }
    }

    int failed = run_test();
    if (target) ti_Close(target);
    if (second) ti_Close(second);
    if (first) ti_Close(first);
    for (int i = 0; i < 3; ++i) {
        ti_Delete(names[i]);
    }

    if (failed) {
        char buf[sizeof("Failed test L-8388608")];
        boot_sprintf(buf, "Failed test L%d", failed);
        puts(buf);
    } else {
        puts("All tests passed");
    }
    while (!os_GetCSC());
    return 0;
}
