/*
 * generic_timer.h - ARM Generic Timer driver for Cortex-A76
 * Uses CNTP (Non-secure EL1 physical timer) for FreeRTOS tick
 */

#ifndef _GENERIC_TIMER_H_
#define _GENERIC_TIMER_H_

#include <stdint.h>

/*============================================================================
 * Function Declarations
 *============================================================================*/

/*
 * Initialize the generic timer.
 * Reads CNTFRQ_EL0 for frequency and prepares for tick setup.
 * Call this before starting the FreeRTOS scheduler.
 */
void generic_timer_init(void);

/*
 * Setup the periodic tick timer.
 * Must be called with the configured tick rate (e.g., configTICK_RATE_HZ).
 * This is the platform-specific vPortSetupTimerInterrupt() implementation.
 */
void vPortSetupTimerInterrupt(void);

/*
 * Clear the timer interrupt condition.
 * Called from the IRQ handler when the timer fires.
 */
void generic_timer_clear_irq(void);

/*
 * Reload the timer for the next tick.
 * Called from the IRQ handler.
 */
void generic_timer_reload(void);

/*
 * Get the timer counter frequency in Hz.
 */
uint64_t generic_timer_get_frequency(void);

/*
 * Enable/disable the physical timer.
 */
void generic_timer_enable(void);
void generic_timer_disable(void);

#endif /* _GENERIC_TIMER_H_ */
