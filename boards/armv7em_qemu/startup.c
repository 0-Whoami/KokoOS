#include <stdint.h>

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

void os_boot(void);
void PendSV_Handler(void);
void SysTick_Handler(void);

static void default_handler(void)
{
    for (;;) {
        __asm__ volatile("wfi");
    }
}

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }
    for (dst = &_sbss; dst < &_ebss; dst++) {
        *dst = 0u;
    }
    os_boot();
    default_handler();
}

__attribute__((section(".isr_vector"), used))
const void *const isr_vector[16] = {
    &_estack,
    Reset_Handler,
    default_handler, /* NMI */
    default_handler, /* HardFault */
    default_handler, /* MemManage */
    default_handler, /* BusFault */
    default_handler, /* UsageFault */
    0, 0, 0, 0,
    default_handler, /* SVCall */
    default_handler, /* DebugMon */
    0,
    PendSV_Handler,
    SysTick_Handler,
};
