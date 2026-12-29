// Run in a disposable CEmu instance. This test fills the archive and forces GC.
#include <fileioc.h>
#include <stdio.h>
#include <string.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/sprintf.h>

#define BIG_SIZE 40000
#define FILLER "GCFILL"

// Open in descending slot order. Archive slot 4, leaving slot 1 in RAM.
static const char names[][9] = { "GCRAM", "GCONE", "GCTWO", "GCTEST", "GCTHREE8" };
static const size_t sizes[] = { 41, 52, 63, BIG_SIZE, 85 };
static volatile unsigned callbacks;
static unsigned char stale_vat[256];
#ifndef STALE_NAME_LENGTH
#define STALE_NAME_LENGTH 200
#endif
static bool deleted;
static volatile bool valid_before, valid_after;

static bool create(const char *name, size_t size, int byte, bool archive)
{
    ti_var_t h = ti_Open(name, "w");
    if (!h || ti_Resize(size, h) != (int)size) return false;
    memset(ti_GetDataPtr(h), byte, size);
    if (archive && (!ti_SetArchiveStatus(true, h) || !ti_IsArchived(h))) return false;
    return ti_Close(h);
}

// Finish on slot 5 so a callback that changes FileIOC's current slot can
// expose an incorrect write to slot 5 when the slot 4 operation resumes.
static bool check_handles(bool moved)
{
    for (ti_var_t h = 1; h <= 5; ++h) {
        if (deleted && h == 5) continue;
        const char *name = names[h - 1];
        bool archived = h != 1 && (h != 4 || moved);
        void *vat;
        char actual[9];
        if (!os_ChkFindSym(OS_TYPE_APPVAR, name, &vat, NULL) ||
            ti_GetVATPtr(h) != vat || !!ti_IsArchived(h) != archived ||
            ti_Tell(h) != h || ti_GetSize(h) != sizes[h - 1]) return false;
        ti_GetName(actual, h);
        if (strcmp(actual, name)) return false;
        const unsigned char *p = ti_GetDataPtr(h);
        if (!p || *p != h || p[sizes[h - 1] - h - 1] != h) return false;
    }
    return true;
}

static void before_gc(void)
{
    callbacks = callbacks * 10 + 1;
    valid_before = check_handles(false);
    // Delete slot 5 without closing it, then replace its dangling VAT pointer
    // with an unmapped-from-the-OS test record. This models overwritten VAT
    // storage without corrupting any live OS entry.
    valid_before = valid_before && ti_Delete(names[4]);
    deleted = true;
    memset(stale_vat, 'X', sizeof stale_vat);
    stale_vat[255] = OS_TYPE_APPVAR;
    stale_vat[255 - 6] = STALE_NAME_LENGTH;
    *(void * volatile *)0xD02584 = stale_vat + 255;
}

static void after_gc(void)
{
    callbacks = callbacks * 10 + 2;
    valid_after = check_handles(true);
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

static int run_test(void)
{
    // One large deleted record per sector leaves enough total free space
    // but no contiguous space for GCTEST. Both names have six bytes.
    unsigned count = 0;
    while (ti_ArchiveHasRoom(BIG_SIZE + 18)) {
        CHECK(++count <= 64);
        CHECK(create(FILLER, BIG_SIZE, 0, true));
        if (count == 1) {
            // Place live records after a record GC will remove.
            for (ti_var_t h = 2; h <= 5; ++h) {
                if (h != 4) CHECK(create(names[h - 1], sizes[h - 1], h, true));
            }
        }
        CHECK(ti_Delete(FILLER));
    }
    CHECK(count);
    CHECK(create(names[0], sizes[0], 1, false));
    CHECK(create(names[3], sizes[3], 4, false));
    for (ti_var_t h = 5; h; --h) {
        CHECK(ti_Open(names[h - 1], "r") == h);
        CHECK(ti_Seek(h, SEEK_SET, h) != -1);
    }
    CHECK(check_handles(false));
    CHECK(!ti_ArchiveHasRoomVar(4));
    ti_SetGCBehavior(before_gc, after_gc);
    CHECK(ti_SetArchiveStatus(true, 4));
    CHECK(callbacks == 12 && valid_before);
    CHECK(valid_after);
    CHECK(check_handles(true));
    return 0;
}

int main(void)
{
    os_ClrHome();
    puts("CEmu only");
    puts("5 fills archive for GC");
    uint8_t key;
    while (!(key = os_GetCSC())) {}
    if (key != sk_5) return 0;

    void *vat;
    for (int i = 0; i <= 5; ++i) {
        const char *name = i == 5 ? FILLER : names[i];
        if (os_ChkFindSym(OS_TYPE_APPVAR, name, &vat, NULL)) {
            puts("Test AppVar exists");
            while (!os_GetCSC()) {}
            return 1;
        }
    }
    int failed = run_test();
    ti_SetGCBehavior(NULL, NULL);
    for (ti_var_t h = 1; h <= 5; ++h) ti_Close(h);
    ti_Delete(FILLER);
    for (int i = 0; i < 5; ++i) ti_Delete(names[i]);

    os_ClrHome();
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
