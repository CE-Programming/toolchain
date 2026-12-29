#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/real.h>
#include <ti/screen.h>
#include <ti/sprintf.h>
#include <ti/vars.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static const char name[] = "VATSTOR4";
static ti_var_t first, second;

static int check_handles(uint8_t type, const char *second_name)
{
    void *entry;
    CHECK(os_ChkFindSym(OS_TYPE_APPVAR, "VATSTOR5", &entry, NULL));
    CHECK(ti_GetVATPtr(first) == entry);
    if (second) {
        CHECK(os_ChkFindSym(type, second_name, &entry, NULL));
        CHECK(ti_GetVATPtr(second) == entry);
        if (type == OS_TYPE_APPVAR) {
            char actual[9];
            ti_GetName(actual, second);
            CHECK(!strcmp(actual, second_name));
            CHECK(ti_Tell(second) == 1);
            CHECK(ti_GetC(second) == 'b');
            CHECK(ti_Seek(1, SEEK_SET, second) != EOF);
        }
    }
    return 0;
}

static int run_case(int existing, int kind)
{
    // B is absent for the first case, so StoOther must grow the VAT.
    real_t value = os_Int24ToReal(7);
    CHECK(ti_SetVar(OS_TYPE_REAL, OS_VAR_A, &value) == 0);
    if (existing) CHECK(ti_SetVar(OS_TYPE_REAL, OS_VAR_B, &value) == 0);
    first = ti_Open("VATSTOR5", "w");
    CHECK(first == 5);
    uint8_t type = kind == 2 ? OS_TYPE_REAL : OS_TYPE_APPVAR;
    const char *second_name = kind == 2 ? OS_VAR_A : name;
    if (kind) {
        second = ti_OpenVar(second_name, kind == 2 ? "r" : "w", type);
        CHECK(second == 4);
        if (kind != 2) {
            CHECK(ti_Write("ab", 1, 2, second) == 2);
            CHECK(ti_Seek(1, SEEK_SET, second) != EOF);
            if (kind == 3) CHECK(ti_SetArchiveStatus(true, second));
        }
    }
    CHECK(check_handles(type, second_name) == 0);
    CHECK(ti_StoVar(OS_TYPE_REAL, OS_VAR_B, OS_TYPE_REAL, OS_VAR_A) == 0);
    CHECK(check_handles(type, second_name) == 0);
    real_t *stored;
    CHECK(ti_RclVar(OS_TYPE_REAL, OS_VAR_B, (void **)&stored) == 0);
    CHECK(!memcmp(stored, &value, sizeof(value)));

    // Exercise the error handler with the currently unsupported list store.
    list_t list = { 1, { value } };
    CHECK(ti_SetVar(OS_TYPE_REAL_LIST, "\x5D" "STSRC", &list) == 0);
    CHECK(ti_StoVar(OS_TYPE_REAL_LIST, "\x5D" "STDST",
                    OS_TYPE_REAL_LIST, "\x5D" "STSRC") != 0);
    CHECK(check_handles(type, second_name) == 0);
    ti_DeleteVar("\x5D" "STSRC", OS_TYPE_REAL_LIST);
    ti_DeleteVar("\x5D" "STDST", OS_TYPE_REAL_LIST);
    if (second) {
        CHECK(ti_Close(second));
        second = 0;
    }
    CHECK(ti_Close(first));
    first = 0;
    ti_Delete("VATSTOR5");
    if (kind == 1 || kind == 3) ti_Delete(name);
    ti_DeleteVar(OS_VAR_A, OS_TYPE_REAL);
    ti_DeleteVar(OS_VAR_B, OS_TYPE_REAL);
    return 0;
}

static int run_test(void)
{
    for (int kind = 0; kind < 4; ++kind) {
        for (int existing = 0; existing < 2; ++existing) {
            int result = run_case(existing, kind);
            if (result) return result;
        }
    }
    return 0;
}

int main(void)
{
    os_ClrHome();
    // Reserve these names before testing, without replacing user variables.
    const char *names[] = { "VATSTOR5", name };
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        void *entry;
        if (os_ChkFindSym(OS_TYPE_APPVAR, names[i], &entry, NULL)) {
            puts("Test AppVar already exists");
            while (!os_GetCSC()) {}
            return 1;
        }
    }
    void *list_entry;
    if (os_ChkFindSym(OS_TYPE_REAL_LIST, "\x5D" "STSRC", &list_entry, NULL) ||
        os_ChkFindSym(OS_TYPE_REAL_LIST, "\x5D" "STDST", &list_entry, NULL)) {
        puts("Test list already exists");
        while (!os_GetCSC()) {}
        return 1;
    }
    // Preserve the calculator's A and B across the test.
    real_t saved[2];
    bool present[2];
    const char *reals[] = { OS_VAR_A, OS_VAR_B };
    for (int i = 0; i < 2; ++i) {
        real_t *data;
        present[i] = ti_RclVar(OS_TYPE_REAL, reals[i], (void **)&data) == 0;
        if (present[i]) saved[i] = *data;
        ti_DeleteVar(reals[i], OS_TYPE_REAL);
    }
    int failed = run_test();
    if (second) ti_Close(second);
    if (first) ti_Close(first);
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) ti_Delete(names[i]);
    for (int i = 0; i < 2; ++i) {
        ti_DeleteVar(reals[i], OS_TYPE_REAL);
        if (present[i]) ti_SetVar(OS_TYPE_REAL, reals[i], &saved[i]);
    }
    ti_DeleteVar("\x5D" "STSRC", OS_TYPE_REAL_LIST);
    ti_DeleteVar("\x5D" "STDST", OS_TYPE_REAL_LIST);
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
