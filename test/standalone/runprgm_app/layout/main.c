#include <stdint.h>

/* An odd .data size requires padding before this aligned BSS (#833). */
static _Alignas(2) volatile uint8_t scratch[12288];
#if DATA_SIZE
static volatile uint8_t initialized[DATA_SIZE] = { 42, [DATA_SIZE - 1] = 123 };
#endif

int main(void)
{
#if DATA_SIZE
    if (initialized[0] != 42 || initialized[DATA_SIZE - 1] != 123) {
        return 1;
    }
#endif
    return scratch[0] || scratch[sizeof scratch - 1];
}
