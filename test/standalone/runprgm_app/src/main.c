#include <stdint.h>
#include <sys/power.h>
#include <ti/error.h>
#include <ti/flags.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/vars.h>

#define APD_ENABLED (1u << 2)
#define APP_SCRATCH ((volatile uint8_t *)0xD1787C)

static volatile int initialized = 42;
static volatile int constructed;
static uint8_t message[64];
/* Exercise an aligned BSS larger than the TI-OS startup copy area (#833). */
static _Alignas(2) volatile uint8_t large_bss[8193];

__attribute__((constructor))
static void init(void)
{
    constructed++;
}

__attribute__((destructor))
static void fini(void)
{
    initialized = 0;
    /* The C callback must still see the disabled state from before exit. */
    os_EnableAPD();
}

static int check_startup(void)
{
    return initialized == 42 && constructed == 1 &&
           large_bss[sizeof large_bss - 1] == 0 &&
           os_TestFlag(API1, APPRUNNING) && !os_TestFlag(API4, FULLSCRNDRAW) &&
           APP_SCRATCH[0] == 0 && APP_SCRATCH[4095] == 0;
}

static void dirty_app_state(void)
{
    os_SetFlag(API4, FULLSCRNDRAW);
    large_bss[sizeof large_bss - 1] = 0xAA;
    APP_SCRATCH[0] = 0x55;
    APP_SCRATCH[4095] = 0xAA;
}

static int after_c(void *data, int retval)
{
    (void)data;
    if (!check_startup() || (os_ApdFlags & APD_ENABLED) || retval != 206 || os_AsmPrgmSize != 0) {
        return 1;
    }
    os_PutStrFull("C callback OK");
    while (!os_GetCSC());
    os_EnableAPD();
    return os_RunPrgm("PRGM2", NULL, 0, NULL);
}

static int after_basic(void *data, int retval)
{
    if (!check_startup() || !(os_ApdFlags & APD_ENABLED) || retval != OS_E_ARGUMENT) {
        return 1;
    }
    for (size_t i = 0; i < sizeof message; ++i) {
        if (((uint8_t *)data)[i] != i) {
            return 1;
        }
    }
    os_PutStrFull("BASIC callback OK");
    while (!os_GetCSC());
    dirty_app_state();
    os_DisableAPD();
    return os_RunPrgm("PRGM2", NULL, 0, after_c);
}

int main(void)
{
    if (!check_startup() || os_RunPrgm("MISSING", NULL, 0, NULL) != OS_RUN_PRGM_NOT_FOUND) {
        return 1;
    }
    /* The stack copy must survive exit handlers and clearing BSS. */
    for (size_t i = 0; i < sizeof message; ++i) {
        message[i] = i;
    }
    dirty_app_state();
    os_EnableAPD();
    return os_RunPrgm("PRGM1", message, sizeof message, after_basic);
}
