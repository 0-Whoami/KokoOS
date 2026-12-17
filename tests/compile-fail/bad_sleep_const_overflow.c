#include <kernel/time.h>

void bad_sleep_call(void)
{
    (void)task_sleep_us(UINT64_MAX);
}
