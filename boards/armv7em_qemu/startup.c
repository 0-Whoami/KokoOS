/**
 * @file boards/armv7em_qemu/startup.c
 * @brief ARMv7E-M (Cortex-M4) reset startup, RAM initialization, and vector table.
 */

#include <stdint.h>

/** @brief Top-of-stack address (end of RAM) provided by the linker script. */
extern uint32_t _estack;
/** @brief Flash load address (LMA) of `.data` section initializers. */
extern uint32_t _sidata;
/** @brief RAM start address (VMA) of the `.data` section. */
extern uint32_t _sdata;
/** @brief RAM end address (VMA) of the `.data` section. */
extern uint32_t _edata;
/** @brief RAM start address of the zero-initialized `.bss` section. */
extern uint32_t _sbss;
/** @brief RAM end address of the zero-initialized `.bss` section. */
extern uint32_t _ebss;

/**
 * @brief OS initialization and scheduler entry point called after RAM setup.
 */
void os_boot(void);

/**
 * @brief Cortex-M PendSV exception handler performing deferred context switches.
 */
void PendSV_Handler(void);

/**
 * @brief Cortex-M SysTick interrupt handler advancing the OS tick counter.
 */
void SysTick_Handler(void);

/**
 * @brief Fallback exception handler spinning in a low-power WFI loop.
 *
 * @note Traps unhandled Cortex-M core exceptions and any unexpected return
 *       from os_boot().
 */
static void default_handler(void)
{
    for (;;) {
        __asm__ volatile("wfi");
    }
}

/**
 * @brief Cortex-M MemManage fault handler (weakly aliases default_handler loop).
 *
 * Overridden by MPU fault handling when `HAS_MPU == 1`.
 */
__attribute__((weak)) void MemManage_Handler(void)
{
    default_handler();
}

/**
 * @brief Hardware reset entry point initializing `.data` and `.bss` before os_boot().
 *
 * Copies `.data` initializers from Flash (`_sidata`) into RAM (`[_sdata, _edata)`),
 * zero-fills `.bss` (`[_sbss, _ebss)`), invokes os_boot(), and traps into
 * default_handler() if os_boot() ever returns.
 */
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

/**
 * @brief Cortex-M4 core exception vector table placed in `.isr_vector` at Flash base.
 */
__attribute__((section(".isr_vector"), used))
const void *const isr_vector[16] = {
    &_estack,
    Reset_Handler,
    default_handler, /* NMI */
    default_handler, /* HardFault */
    MemManage_Handler, /* MemManage */
    default_handler, /* BusFault */
    default_handler, /* UsageFault */
    0, 0, 0, 0,
    default_handler, /* SVCall */
    default_handler, /* DebugMon */
    0,
    PendSV_Handler,
    SysTick_Handler,
};
