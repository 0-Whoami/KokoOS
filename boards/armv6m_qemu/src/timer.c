/**
 * @file boards/armv6m_qemu/src/timer.c
 * @brief MPS2-AN386 CMSDK APB Dual-Timer backend for ARMv6-M (uses NVIC_ISPR0 instead of NVIC_STIR).
 */

#include <kernel/arch.h>
#include <kernel/board.h>
#include <kernel/sched.h>
#include <stdint.h>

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

#define TIMER_MAX_LOAD    0xFFFFFFFFu

#define DUALTIMER_IRQ     10u
#define NVIC_ISER0        (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ISPR0        (*(volatile uint32_t *)0xE000E200u)
#define NVIC_ICPR0        (*(volatile uint32_t *)0xE000E280u)
#define NVIC_IPR2         (*(volatile uint32_t *)0xE000E408u)

static volatile uint8_t deadline_pending_sw;

#if COUNTER_BITS == 32

_Static_assert(TICK_MAX_DELAY <= TIMER_MAX_LOAD,
               "TICK_MAX_DELAY must fit in 32-bit DTIMER2_LOAD");

void board_timer_init(void)
{
    deadline_pending_sw = 0u;

    DTIMER1_CTRL   = 0u;
    DTIMER2_CTRL   = 0u;
    DTIMER1_INTCLR = 1u;
    DTIMER2_INTCLR = 1u;

    /* Lowest NVIC priority for DualTimer IRQ 10 (byte 2 of IPR2, 2-bit priority on ARMv6-M). */
    NVIC_IPR2  = (NVIC_IPR2 & ~(0xFFu << 16)) | (0xC0u << 16);
    NVIC_ICPR0 = (1u << DUALTIMER_IRQ);
    NVIC_ISER0 = (1u << DUALTIMER_IRQ);

    /* Timer 1: 32-bit free-running periodic counter at COUNTER_HZ (no wrap IRQ needed). */
    DTIMER1_LOAD = TIMER_MAX_LOAD;
    DTIMER1_CTRL = DTIMER_CTRL_ENABLE | DTIMER_CTRL_PERIODIC | DTIMER_CTRL_32BIT;
}

tick_t board_counter_read(void)
{
    return (tick_t)(TIMER_MAX_LOAD - DTIMER1_VALUE);
}

void board_deadline_set(tick_t abs_tick)
{
    tick_t now     = board_counter_read();
    DTIMER2_CTRL   = 0u;
    DTIMER2_INTCLR = 1u;

    stick_t delta = (stick_t)(abs_tick - now);
    if (delta <= 0) {
        deadline_pending_sw = 1u;
        NVIC_ISPR0          = (1u << DUALTIMER_IRQ);
        return;
    }

    deadline_pending_sw = 0u;
    DTIMER2_LOAD        = (uint32_t)delta;
    DTIMER2_CTRL        = DTIMER_CTRL_ENABLE | DTIMER_CTRL_ONESHOT | DTIMER_CTRL_INTEN | DTIMER_CTRL_32BIT;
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
 * @brief CMSDK Dual-Timer interrupt handler (IRQ 10) servicing one-shot wakeup.
 */
void DualTimer_Handler(void);

void DualTimer_Handler(void)
{
    if ((DTIMER2_MIS & 1u) != 0u || deadline_pending_sw != 0u) {
        deadline_pending_sw = 0u;
        DTIMER2_CTRL        = 0u;
        DTIMER2_INTCLR      = 1u;
        sched_timer_isr();
    }
}

#else /* COUNTER_BITS == 64 */

static volatile uint32_t wrap_epoch;

void board_timer_init(void)
{
    wrap_epoch          = 0u;
    deadline_pending_sw = 0u;

    DTIMER1_CTRL   = 0u;
    DTIMER2_CTRL   = 0u;
    DTIMER1_INTCLR = 1u;
    DTIMER2_INTCLR = 1u;

    NVIC_IPR2  = (NVIC_IPR2 & ~(0xFFu << 16)) | (0xC0u << 16);
    NVIC_ICPR0 = (1u << DUALTIMER_IRQ);
    NVIC_ISER0 = (1u << DUALTIMER_IRQ);

    DTIMER1_LOAD = TIMER_MAX_LOAD;
    DTIMER1_CTRL = DTIMER_CTRL_ENABLE | DTIMER_CTRL_PERIODIC | DTIMER_CTRL_INTEN | DTIMER_CTRL_32BIT;
}

tick_t board_counter_read(void)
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

    return ((uint64_t)e1 << 32) | (uint64_t)(TIMER_MAX_LOAD - val);
}

void board_deadline_set(tick_t abs_tick)
{
    tick_t now     = board_counter_read();
    DTIMER2_CTRL   = 0u;
    DTIMER2_INTCLR = 1u;

    if ((stick_t)(abs_tick - now) <= 0) {
        deadline_pending_sw = 1u;
        NVIC_ISPR0          = (1u << DUALTIMER_IRQ);
        return;
    }

    deadline_pending_sw = 0u;
    uint64_t delta      = abs_tick - now;
    uint32_t pre        = DTIMER_CTRL_PRE_1;
    uint32_t load       = TIMER_MAX_LOAD;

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
        load = TIMER_MAX_LOAD;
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

#endif /* COUNTER_BITS */
