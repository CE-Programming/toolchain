#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <ti/screen.h>
#include <ti/getcsc.h>
#include <ti/sprintf.h>
#include <sys/util.h>
#include <fileioc.h>
#include <errno.h>
#include <stdint.h>

#define C(expr) if (!(expr)) { return __LINE__; }
#define TEST(test) { ret = test; if (ret != 0) { return ret; }}

static const char *name0 = "foo1";
static const char *name1 = "bar2";
static const char *name2 = "foobar3";

int test_fileioc_rename(void) {
    uint8_t test_fileioc;
    uint8_t other_fileioc;

    test_fileioc = ti_Open(name0, "w");
    other_fileioc = ti_Open(name2, "w");

    C(test_fileioc != 0);
    C(other_fileioc != 0);

    // close out of order

    C(ti_Close(other_fileioc) != 0);
    C(ti_Close(test_fileioc) != 0);

    // test renames

    // old name doesn't exist
    C(ti_Rename(name1, name0) != 0);

    // new name already exists
    C(ti_Rename(name0, name2) != 0);

    // valid rename
    C(ti_Rename(name0, name1) == 0);

    // delete a file that doesn't exist
    C(ti_Delete(name0) == 0);

    // delete a valid file
    C(ti_Delete(name1) != 0);

    // delete the same file again
    C(ti_Delete(name1) == 0);

    // delete a valid file
    C(ti_Delete(name2) != 0);

    return 0;
}

int test_stdio_rename(void) {
    FILE *test_stdio;
    FILE *other_stdio;

    test_stdio = fopen(name0, "w");
    other_stdio = fopen(name2, "w");

    C(test_stdio != NULL);
    C(other_stdio != NULL);

    C(fclose(other_stdio) == 0);
    C(fclose(test_stdio) == 0);

    // old name doesn't exist
    C(rename(name1, name0) != 0);

    // new name already exists
    C(rename(name0, name2) != 0);

    // valid rename
    C(rename(name0, name1) == 0);

    // delete a file that doesn't exist
    C(remove(name0) != 0);

    // delete a valid file
    C(remove(name1) == 0);

    // delete the same file again
    C(remove(name1) != 0);

    // delete a valid file
    C(remove(name2) == 0);

    return 0;
}

static int check_typed_rename(uint8_t type, const char *old_name,
                              const char *new_name, const void *value,
                              size_t size, bool archived)
{
    void *vat, *data;
    ti_DeleteVar(old_name, type);
    ti_DeleteVar(new_name, type);
    C(ti_SetVar(type, old_name, value) == 0);
    if (archived) {
        ti_var_t handle = ti_OpenVar(old_name, "r", type);
        C(handle);
        C(ti_SetArchiveStatus(true, handle));
        C(ti_Close(handle));
    }

    C(ti_RenameVar(old_name, new_name, type) == 0);
    C(!os_ChkFindSym(type, old_name, &vat, &data));
    C(os_ChkFindSym(type, new_name, &vat, &data));
    ti_var_t handle = ti_OpenVar(new_name, "r", type);
    C(handle && !!ti_IsArchived(handle) == archived);
    // Compare every byte, including size/dimensions and all list elements.
    C(!memcmp((const char *)ti_GetDataPtr(handle) - 2, value, size));
    C(ti_Close(handle));
    C(ti_DeleteVar(new_name, type));
    return 0;
}

static int test_typed_rename(void)
{
    real_t real = os_Int24ToReal(123);
    cplx_t cplx = { real, os_Int24ToReal(-7) };
    struct { uint16_t size; char data[5]; } str = { 5, { 'H','e','l','l','o' } };
    struct { uint8_t cols, rows; real_t items[4]; } matrix =
        { 2, 2, { real, os_Int24ToReal(-2), os_Int24ToReal(3), os_Int24ToReal(4) } };
    struct { uint16_t dim; real_t items[3]; } list =
        { 3, { real, os_Int24ToReal(-11), os_Int24ToReal(987) } };
    struct { uint16_t dim; cplx_t items[2]; } cplx_list =
        { 2, { cplx, { os_Int24ToReal(9), real } } };
    int ret;
    for (int archived = 0; archived < 2; ++archived) {
        TEST(check_typed_rename(OS_TYPE_STR, OS_VAR_STR8, OS_VAR_STR9,
                               &str, sizeof str, archived));
        TEST(check_typed_rename(OS_TYPE_MATRIX, OS_VAR_MAT_I, OS_VAR_MAT_J,
                               &matrix, sizeof matrix, archived));
        TEST(check_typed_rename(OS_TYPE_REAL_LIST, "\x5D" "FOLD", "\x5D" "FNEW",
                               &list, sizeof list, archived));
        TEST(check_typed_rename(OS_TYPE_CPLX_LIST, "\x5D" "FCOLD", "\x5D" "FCNEW",
                               &cplx_list, sizeof cplx_list, archived));
        TEST(check_typed_rename(OS_TYPE_REAL, OS_VAR_P, OS_VAR_Q,
                               &real, sizeof real, archived));
        TEST(check_typed_rename(OS_TYPE_CPLX, OS_VAR_P, OS_VAR_Q,
                               &cplx, sizeof cplx, archived));
    }
    return 0;
}

int run_tests(void) {
    int ret = 0;

    TEST(test_fileioc_rename());
    TEST(test_typed_rename());
    TEST(test_stdio_rename());

    return ret;
}

int main(void) {
    os_ClrHome();
    errno = 0;
    int failed_test = run_tests();
    if (errno != 0) {
        perror(NULL);
    }
    if (failed_test != 0) {
        char buf[sizeof("Failed test L-8388608")];
        boot_sprintf(buf, "Failed test L%d", failed_test);
        puts(buf);
    } else {
        puts("All tests passed");
    }

    while (!os_GetCSC());

    return 0;
}
