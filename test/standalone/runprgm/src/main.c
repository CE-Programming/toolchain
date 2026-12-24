#include <stdio.h>
#include <sys/power.h>
#include <ti/flags.h>
#include <ti/getcsc.h>
#include <ti/screen.h>
#include <ti/vars.h>

extern void fillStacks(void);
extern int checkStacks(void);

static int launching;

__attribute__((destructor))
static void fini(void)
{
    if (launching == 1) {
        os_DisableAPD();
    } else if (launching == 2) {
        os_EnableAPD();
    }
}

static int after_stop(void *data, int retval)
{
    int interactive = *(int *)data;
    os_ClrHome();
    if (retval != 0) {
        puts("Unexpected Stop status");
    } else if (!!os_TestFlag(APD, ABLE) != !interactive) {
        puts("APD not restored");
    } else if (os_TestFlag(HOOKS4, PARSER)) {
        puts("Unexpected parser hook");
    } else if (!interactive) {
        interactive = 1;
        fillStacks();
        os_DisableAPD();
        launching = 2;
        return os_RunPrgm("ASKSTOP", &interactive, sizeof interactive, after_stop);
    } else if (!checkStacks()) {
        puts("Parser state lost");
    } else {
        os_EnableAPD();
        puts("All tests passed");
    }
    while (!os_GetCSC());
    return 0;
}

int main(void)
{
    int interactive = 0;
    os_EnableAPD();
    launching = 1;
    return os_RunPrgm("STOP", &interactive, sizeof interactive, after_stop);
}
