/*
 * generic_timer.c - ARM Generic Timer driver implementation
 *
 * Uses the Non-secure EL1 Physical Timer (CNTP).
 * System registers:
 *   CNTFRQ_EL0  - Counter Frequency (RO)
 *   CNTPCT_EL0  - Physical Counter Value (RO)
 *   CNTP_CTL_EL0 - Physical Timer Control
 *       Bit 0: ENABLE - Timer enable
 *       Bit 1: IMASK  - Interrupt mask (1=masked)
 *       Bit 2: ISTATUS - Interrupt status (1=asserted)
 *   CNTP_TVAL_EL0 - Physical Timer Value (count-down)
 *   CNTP_CVAL_EL0 - Physical Timer Compare Value (absolute)
 *
 * The timer fires when CNTPCT >= CNTP_CVAL,
 * or equivalently when CNTP_TVAL counts down to 0.
 *
 * IMPORTANT: CNTP_TVAL_EL0 does NOT auto-reload.  The tick handler
 * MUST write a new TVAL value every tick to keep the periodic 1 ms
 * cadence.  Otherwise the counter wraps through 0xFFFFFFFF and the
 * next interrupt arrives only after ~68 seconds.
 */

#include "generic_timer.h"
#include "FreeRTOS.h"          /* for configTICK_RATE_HZ */
#include "uart.h"

/*============================================================================
 * Static variables
 *============================================================================*/
static uint64_t g_cntfrq = 0;       /* Counter frequency in Hz */
static uint32_t g_tick_period = 0;  /* Timer reload value in counter ticks */

/*============================================================================
 * System Register Access Helpers
 *============================================================================*/

static inline uint64_t read_cntfrq_el0(void)
{
    uint64_t val;
    __asm__ volatile("mrs %0, CNTFRQ_EL0" : "=r" (val));
    return val;
}

static inline uint64_t read_cntpct_el0(void)
{
    uint64_t val;
    __asm__ volatile("mrs %0, CNTPCT_EL0" : "=r" (val));
    return val;
}

static inline uint32_t read_cntp_ctl_el0(void)
{
    uint64_t val;
    __asm__ volatile("mrs %0, CNTP_CTL_EL0" : "=r" (val));
    return (uint32_t)val;
}

static inline void write_cntp_ctl_el0(uint32_t val)
{
    __asm__ volatile("msr CNTP_CTL_EL0, %0" :: "r" ((uint64_t)val));
}

static inline void write_cntp_tval_el0(uint32_t val)
{
    __asm__ volatile("msr CNTP_TVAL_EL0, %0" :: "r" ((uint64_t)val));
}

static inline void write_cntp_cval_el0(uint64_t val)
{
    __asm__ volatile("msr CNTP_CVAL_EL0, %0" :: "r" (val));
}

/*============================================================================
 * generic_timer_init - Read frequency, compute tick period
 *============================================================================*/
void generic_timer_init(void)
{
    g_cntfrq = read_cntfrq_el0();

    /* 
     * Default to 62.5 MHz if counter frequency is not set (QEMU virt default).
     * In practice, CNTFRQ_EL0 is set by firmware/QEMU.
     */
    if (g_cntfrq == 0) {
        g_cntfrq = 62500000ULL;
    }
}

/*============================================================================
 * vPortSetupTimerInterrupt - Called by FreeRTOS when scheduler starts
 *
 * Configures and enables the periodic physical timer interrupt.
 *============================================================================*/
void vPortSetupTimerInterrupt(void)
{
    /* Compute tick reload value */
    g_tick_period = (uint32_t)(g_cntfrq / configTICK_RATE_HZ);

    /* Mask the interrupt (bit 1 = 1) while configuring */
    write_cntp_ctl_el0(2);

    /* Set the initial timeout */
    write_cntp_tval_el0(g_tick_period);

    /* Enable timer with interrupt unmasked: bit 0 = 1 (Enable), bit 1 = 0 (Unmask) */
    write_cntp_ctl_el0(1);

    __asm__ volatile("dsb sy" ::: "memory");
    __asm__ volatile("isb" ::: "memory");

    uart_puts("[TICK] Timer started, period=");
    uart_put_hex32(g_tick_period);
    uart_puts(" ticks\r\n");

    uint32_t ctl = read_cntp_ctl_el0();
    uart_puts("[TICK] CNTP_CTL=");
    uart_put_hex32(ctl);
    uart_puts(" (EN=");
    uart_putc((ctl & 1) ? '1' : '0');
    uart_puts(" IM=");
    uart_putc((ctl & 2) ? '1' : '0');
    uart_puts(" IST=");
    uart_putc((ctl & 4) ? '1' : '0');
    uart_puts(")\r\n");
}

/*============================================================================
 * generic_timer_clear_irq - Clear ISTATUS and re-arm the timer
 *
 * Writing a non-zero value to CNTP_TVAL_EL0 clears the ISTATUS bit
 * and loads the new countdown value.  The timer stays enabled so the
 * next period starts immediately.
 *
 * This MUST be called from the tick handler BEFORE xTaskIncrementTick
 * so that tick processing overhead does not eat into the next period.
 *============================================================================*/
void generic_timer_clear_irq(void)
{
    /*
     * Write the tick period directly to TVAL.
     * This atomically:  (a) clears CNTP_CTL_EL0.ISTATUS
     *                   (b) loads the countdown with g_tick_period
     * Timer remains enabled → next tick fires after exactly 1 ms.
     */
    write_cntp_tval_el0(g_tick_period);

    __asm__ volatile("dsb sy" ::: "memory");
}

/*============================================================================
 * generic_timer_reload - Reload timer value for next period
 *============================================================================*/
void generic_timer_reload(void)
{
    write_cntp_tval_el0(g_tick_period);

    /* Re-enable timer with interrupt unmasked */
    write_cntp_ctl_el0(1);

    __asm__ volatile("dsb sy" ::: "memory");
}

/*============================================================================
 * generic_timer_get_frequency - Return counter frequency
 *============================================================================*/
uint64_t generic_timer_get_frequency(void)
{
    return g_cntfrq;
}

/*============================================================================
 * generic_timer_enable - Enable the physical timer
 *============================================================================*/
void generic_timer_enable(void)
{
    write_cntp_ctl_el0(1);
    __asm__ volatile("dsb sy" ::: "memory");
}

/*============================================================================
 * generic_timer_disable - Disable the physical timer
 *============================================================================*/
void generic_timer_disable(void)
{
    write_cntp_ctl_el0(0);
    __asm__ volatile("dsb sy" ::: "memory");
}
