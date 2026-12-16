/**
 * @file boards/armv7em_qemu/timer.c
 * @brief MPS2-AN386 CMSDK APB Dual-Timer backend for 64-bit monotonic time and one-shot deadlines.
 */

#include "arch.h"
#include "sched.h"
#include <stdint.h>

#if !ENABLE_PERIODIC_TICK

#define DUALTIMER_BASE    0x40002000u
#define DTIMER1_LOAD      (*(volatile uint32_t *)(DUALTIMER_BASE + 0x00u))
#define DTIMER1_VALUE     (*(volatile uint32_t *)(DUALTIMER_BASE + 0x04u))
#define DTIMER1_CTRL      (*(volatile uint32_t *)(DUALTIMER_BASE + 0x08u))
#define DTIMER1_INTCLR    (*(volatile uint32_t *)(DUALTIMER_BASE + 0x0Cu))
#define DTIMER1_RIS       (*(volatile uint32_t *)(DUALTIMER_BASE + 0x10u))
#define DTIMER1_MIS       (*(volatile uint32_t *)(DUALTIMER_BASE + 0x14u))

#define DTIMER2_LOAD      (*(volatile uint32_t *)(DUALTIMER_BASE + 0x20u))
#define DTIMER2_VALUE     (*(volatile uint32_t *)(DUALTIMER_BASE + 0x24u))
#define DTIMER2_CTRL      (*(volatile uint32_t *)(DUALTIMER_BASE + 0x28u))
#define DTIMER2_INTCLR    (*(volatile uint32_t *)(DUALTIMER_BASE + 0x2Cu))
#define DTIMER2_RIS       (*(volatile uint32_t *)(DUALTIMER_BASE + 0x30u))
#define DTIMER2_MIS       (*(volatile uint32_t *)(DUALTIMER_BASE + 0x34u))

#define DTIMER_CTRL_ONESHOT  (1u << 0)
#define DTIMER_CTRL_32BIT    (1u << 1)
#define DTIMER_CTRL_PRE_1    (0u << 2)
#define DTIMER_CTRL_PRE_16   (1u << 2)
#define DTIMER_CTRL_PRE_256  (2u << 2)
#define DTIMER_CTRL_INTEN    (1u << 5)
#define DTIMER_CTRL_PERIODIC (1u << 6)
#define DTIMER_CTRL_ENABLE   (1u << 7)

#define DUALTIMER_IRQ     10u
#define NVIC_ISER0        (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ICPR0        (*(volatile uint32_t *)0xE000E280u)
#define NVIC_IPR2         (*(volatile uint32_t *)0xE000E408u)
#define NVIC_STIR         (*(volatile uint32_t *)0xE000EF00u)

static volatile uint32_t wrap_epoch;
static volatile uint8_t  deadline_pending_sw;

void board_timer_init(void)
{
    wrap_epoch          = 0u;
    deadline_pending_sw = 0u;

    DTIMER1_CTRL   = 0u;
    DTIMER2_CTRL   = 0u;
    DTIMER1_INTCLR = 1u;
    DTIMER2_INTCLR = 1u;

    /* Lowest kernel-level NVIC priority for DualTimer IRQ 10 (byte 2 of IPR2). */
    NVIC_IPR2  = (NVIC_IPR2 & ~(0xFFu << 16)) | (0xFFu << 16);
    NVIC_ICPR0 = (1u << DUALTIMER_IRQ);
    NVIC_ISER0 = (1u << DUALTIMER_IRQ);

    /* Timer 1: 32-bit free-running periodic wrap counter at COUNTER_HZ. */
    DTIMER1_LOAD = 0xFFFFFFFFu;
    DTIMER1_CTRL = DTIMER_CTRL_ENABLE | DTIMER_CTRL_PERIODIC | DTIMER_CTRL_INTEN | DTIMER_CTRL_32BIT;
}

uint64_t board_counter_read(void)
{
    uint32_t e1;
    uint32_t e2;
    uint32_t val;

    do {
        e1  = wrap_epoch;
        val = DTIMER1_VALUE;
        if ((DTIMER1_RIS & 1u) != 0u && val > 0x80000000u) {
            e1++;
        }
        e2 = wrap_epoch;
    } while (e1 != e2 && (DTIMER1_RIS & 1u) == 0u);

    return ((uint64_t)e1 << 32) | (uint64_t)(0xFFFFFFFFu - val);
}

void board_deadline_set(uint64_t abs_tick)
{
    uint64_t now = board_counter_read();
    DTIMER2_CTRL   = 0u;
    DTIMER2_INTCLR = 1u;

    if (abs_tick <= now) {
        deadline_pending_sw = 1u;
        NVIC_STIR           = DUALTIMER_IRQ;
        return;
    }

    deadline_pending_sw = 0u;
    uint64_t delta      = abs_tick - now;
    uint32_t pre        = DTIMER_CTRL_PRE_1;
    uint32_t load       = 0xFFFFFFFFu;

    if (delta <= 0xFFFFFFFFULL) {
        load = (uint32_t)delta;
        pre  = DTIMER_CTRL_PRE_1;
    } else if ((delta >> 4) <= 0xFFFFFFFFULL) {
        load = (uint32_t)(delta >> 4);
        pre  = DTIMER_CTRL_PRE_16;
    } else if ((delta >> 8) <= 0xFFFFFFFFULL) {
        load = (uint32_t)(delta >> 8);
        pre  = DTIMER_CTRL_PRE_256;
    } else {
        load = 0xFFFFFFFFu;
        pre  = DTIMER_CTRL_PRE_256;
    }
    if (load == 0u) {
        load = 1u;
    }

    DTIMER2_LOAD = load;
    DTIMER2_CTRL = DTIMER_CTRL_ENABLE | DTIMER_CTRL_ONESHOT | DTIMER_CTRL_INTEN | DTIMER_CTRL_32BIT | pre;
}

void board_deadline_disable(void)
{
    deadline_pending_sw = 0u;
    DTIMER2_CTRL        = 0u;
    DTIMER2_INTCLR      = 1u;
}

int board_deadline_pending(void)
{
    return (deadline_pending_sw != 0u) || ((DTIMER2_RIS & 1u) != 0u);
}

/**
 * @brief CMSDK Dual-Timer interrupt handler (IRQ 10) servicing overflow and one-shot wakeup.
 */
void DualTimer_Handler(void);

void DualTimer_Handler(void)
{
    if ((DTIMER1_MIS & 1u) != 0u) {
        DTIMER1_INTCLR = 1u;
        wrap_epoch++;
    }
    if ((DTIMER2_MIS & 1u) != 0u || deadline_pending_sw != 0u) {
        deadline_pending_sw = 0u;
        DTIMER2_CTRL        = 0u;
        DTIMER2_INTCLR      = 1u;
        sched_timer_isr();
    }
}

#endif /* !ENABLE_PERIODIC_TICK */
