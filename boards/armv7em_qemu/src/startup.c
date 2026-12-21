/**
 * @file boards/armv7em_qemu/src/startup.c
 * @brief ARMv7E-M (QEMU MPS2-AN386) reset startup, RAM init, and core+IRQ vector table.
 */

#include <stdint.h>

#include <kernel/config.h>

/** @brief Number of entries in the vector table (core-only when timers are disabled). */
#if ENABLE_TIMERS
#define ISR_VECTOR_LEN 27
#else
#define ISR_VECTOR_LEN 16
#endif

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

void os_boot(void);
void Reset_Handler(void);
void MemManage_Handler(void);
void PendSV_Handler(void);
#if ENABLE_TIMERS
__attribute__((weak)) void DualTimer_Handler(void);
#endif

static void default_handler(void)
{
    for (;;) {
        __asm__ volatile("wfi");
    }
}

__attribute__((weak)) void MemManage_Handler(void)
{
    default_handler();
}

#if ENABLE_TIMERS
__attribute__((weak)) void DualTimer_Handler(void)
{
    default_handler();
}
#endif

void Reset_Handler(void)
{
    uint32_t *dst = &_sdata;
    if (dst < &_edata) {
        uint32_t *src = &_sidata;
        do {
            *dst++ = *src++;
        } while (dst < &_edata);
    }
    for (dst = &_sbss; dst < &_ebss; dst++) {
        *dst = 0u;
    }
    os_boot();
    default_handler();
}

__attribute__((section(".isr_vector"), used))
const void *const isr_vector[ISR_VECTOR_LEN] = {
    &_estack,
    Reset_Handler,
    default_handler, /* NMI */
    default_handler, /* HardFault */
    MemManage_Handler,
    default_handler, /* BusFault */
    default_handler, /* UsageFault */
    0, 0, 0, 0,
    default_handler, /* SVCall */
    default_handler, /* DebugMon */
    0,
    PendSV_Handler,
    default_handler, /* SysTick */
#if ENABLE_TIMERS
    /* External NVIC IRQs 0..10 */
    default_handler, /* IRQ 0 */
    default_handler, /* IRQ 1 */
    default_handler, /* IRQ 2 */
    default_handler, /* IRQ 3 */
    default_handler, /* IRQ 4 */
    default_handler, /* IRQ 5 */
    default_handler, /* IRQ 6 */
    default_handler, /* IRQ 7 */
    default_handler, /* IRQ 8 */
    default_handler, /* IRQ 9 */
    DualTimer_Handler /* IRQ 10: CMSDK APB Dual-Timer */
#endif
};
