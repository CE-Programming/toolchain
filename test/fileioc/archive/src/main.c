#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/sprintf.h>

static const char names[][9] = { "VAT165A", "VAT165B", "VAT165C" };
static ti_var_t first, second, target;

static bool check_slot4(void)
{
    char name[9];
    ti_GetName(name, second);
    return !strcmp(name, names[1]);
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int run_test(void)
{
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
