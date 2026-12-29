// Run in a disposable CEmu instance. This test temporarily consumes free RAM.
#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/real.h>
#include <ti/screen.h>
#include <ti/sprintf.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)
static const char fillers[][9] = { "FAFILL0", "FAFILL1", "FAFILL2", "FAFILL3" };

static int check_open(uint8_t type, const char *name, const void *value, size_t size)
{
    CHECK(ti_SetVar(type, name, value) == 0);
    ti_var_t handle = ti_OpenVar(name, "r", type);
    CHECK(handle && ti_SetArchiveStatus(true, handle));
    ti_Close(handle);

    // Enough space remains for the real data, but not for the incorrect
    // thousands-of-bytes count read from the archive record prefix.
    for (unsigned i = 0; i < 4 && os_MemChk(NULL) > 2000; ++i) {
        size_t available = os_MemChk(NULL);
        size_t amount = available > 61000 ? 60000 : available - 1100;
        handle = ti_Open(fillers[i], "w");
        CHECK(handle);
        ti_Resize(amount, handle);
        CHECK(ti_GetSize(handle) == amount);
        ti_Close(handle);
    }
    size_t available = os_MemChk(NULL);
    CHECK(available >= size + 100 && available < 2000);
    static const char *const modes[] = { "r+", "a", "a+" };
    for (unsigned mode = 0; mode < 3; ++mode) {
        for (unsigned slack = 0; slack <= 12; ++slack) {
            ti_var_t filler = ti_Open("FATIGHT", "w");
            CHECK(filler);
            size_t target = size + slack;
            size_t amount = os_MemChk(NULL) - target;
            CHECK(ti_Resize(amount, filler) == (int)amount);
            CHECK(os_MemChk(NULL) == target);
            handle = ti_OpenVar(name, modes[mode], type);
            CHECK(slack < 9 ? !handle : !!handle);
            // Free the temporary filler before checking or rearchiving data.
            ti_Close(filler);
            ti_Delete("FATIGHT");
            if (handle) {
                CHECK(ti_Rewind(handle) == 0);
                CHECK(!memcmp((const char *)ti_GetDataPtr(handle) - 2, value, size));
                CHECK(ti_SetArchiveStatus(true, handle));
                ti_Close(handle);
            }
        }
    }
    for (unsigned i = 0; i < sizeof modes / sizeof *modes; ++i) {
        handle = ti_OpenVar(name, modes[i], type);
        CHECK(handle && !ti_IsArchived(handle));
        CHECK(ti_Tell(handle) == (modes[i][0] == 'a' ? ti_GetSize(handle) : 0));
        CHECK(ti_Rewind(handle) == 0);
        CHECK(!memcmp((const char *)ti_GetDataPtr(handle) - 2, value, size));
        if (i + 1 < sizeof modes / sizeof *modes) {
            CHECK(ti_SetArchiveStatus(true, handle));
        }
        ti_Close(handle);
    }

    for (unsigned i = 0; i < 4; ++i) ti_Delete(fillers[i]);
    ti_DeleteVar(name, type);
    return 0;
}

static int run_test(void)
{
    var_t appvar = { 1, { 'X' } };
    real_t real = os_Int24ToReal(123);
    struct { uint16_t dim; real_t items[3]; } list = { 3, { real, real, real } };
    struct { uint8_t cols, rows; real_t items[4]; } matrix =
        { 2, 2, { real, real, real, real } };
    int result = check_open(OS_TYPE_APPVAR, "FAPPEND", &appvar, sizeof appvar);
    if (!result) result = check_open(OS_TYPE_REAL_LIST, "\x5D" "FAUD", &list, sizeof list);
    if (!result) result = check_open(OS_TYPE_MATRIX, OS_VAR_MAT_J, &matrix, sizeof matrix);
    if (!result) result = check_open(OS_TYPE_REAL, OS_VAR_Q, &real, sizeof real);
    return result;
}

int main(void)
{
    os_ClrHome();
    int failed = run_test();
    // Also release fillers after a failed check.
    for (ti_var_t handle = 1; handle <= 5; ++handle) ti_Close(handle);
    for (unsigned i = 0; i < 4; ++i) ti_Delete(fillers[i]);
    ti_Delete("FAPPEND");
    ti_Delete("FATIGHT");
    ti_DeleteVar("\x5D" "FAUD", OS_TYPE_REAL_LIST);
    ti_DeleteVar(OS_VAR_MAT_J, OS_TYPE_MATRIX);
    ti_DeleteVar(OS_VAR_Q, OS_TYPE_REAL);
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
