/*
 * main.c - FreeRTOS Application Entry Point
 * Platform: Cortex-A76 (AArch64), QEMU virt, GICv3
 *
 * Boot flow:
 *   _start (startup.S) -> boot_main() -> Hardware init -> tasks -> scheduler
 */

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"

#include "uart.h"
#include "gic.h"
#include "generic_timer.h"

/*------------------------------------------------------------------------------
 * External: variable used by FreeRTOS ARM_CA72_64_Bit port
 * Set to pdTRUE in vApplicationIRQHandler when tick requires context switch.
 *------------------------------------------------------------------------------*/
extern volatile uint64_t ullPortYieldRequired;

/*============================================================================
 * Simple printf implementation for UART output
 *============================================================================*/

static void uart_print_uint(uint32_t val)
{
    char buf[12];
    int i = 0;
    if (val == 0) {
        uart_putc('0');
        return;
    }
    while (val > 0) {
        buf[i++] = '0' + (val % 10);
        val /= 10;
    }
    while (i > 0) {
        uart_putc(buf[--i]);
    }
}

static void uart_print_hex(uint32_t val, int digits)
{
    char hex[] = "0123456789ABCDEF";
    for (int i = digits - 1; i >= 0; i--) {
        uart_putc(hex[(val >> (i * 4)) & 0xF]);
    }
}

static void vprint(const char *fmt, va_list args)
{
    while (*fmt) {
        if (*fmt != '%') {
            uart_putc(*fmt++);
            continue;
        }
        fmt++;
        switch (*fmt) {
        case 's': {
            const char *s = va_arg(args, const char *);
            uart_puts(s ? s : "(null)");
            break;
        }
        case 'd': {
            int d = va_arg(args, int);
            if (d < 0) { uart_putc('-'); d = -d; }
            uart_print_uint((uint32_t)d);
            break;
        }
        case 'u':
            uart_print_uint(va_arg(args, uint32_t));
            break;
        case 'x':
            uart_print_hex(va_arg(args, uint32_t), 8);
            break;
        case 'p':
            uart_puts("0x");
            uart_print_hex((uint32_t)(uintptr_t)va_arg(args, void *), 8);
            break;
        case 'c':
            uart_putc((char)va_arg(args, int));
            break;
        default:
            uart_putc(*fmt);
            break;
        }
        fmt++;
    }
}

static void print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprint(fmt, args);
    va_end(args);
}

/*============================================================================
 * FreeRTOS Required Callbacks
 *============================================================================*/

/*
 * vApplicationIRQHandler - Called by FreeRTOS IRQ assembly wrapper.
 *
 * The port reads ICC_IAR1_EL1 and passes its value as ulICCIAR.
 * Our job: handle interrupts (timer tick), clear them, and signal
 * if a context switch is needed.
 */
void vApplicationIRQHandler(uint32_t ulICCIAR)
{
    uint32_t ulInterruptID = ulICCIAR & 0x3FF;

    if (ulInterruptID == TIMER_PPI_ID) {
        /*
         * Clear ISTATUS and re-arm the timer for the next period.
         * Must happen BEFORE xTaskIncrementTick so tick processing
         * overhead does not shorten the next tick interval.
         */
        generic_timer_clear_irq();

        /* Increment the system tick */
        if (xTaskIncrementTick() != pdFALSE) {
            /* Signal port assembly that a context switch is needed */
            ullPortYieldRequired = pdTRUE;
        }
        /* generic_timer_reload() is NOT called here –
         * generic_timer_clear_irq() already reloaded TVAL. */
    }
    /* Add other interrupt handlers here (e.g., UART) */
}

/*
 * vApplicationGetTimerTaskMemory - Required for static timer allocation
 */
#if (configSUPPORT_STATIC_ALLOCATION == 1)
void vApplicationGetTimerTaskMemory(StaticTask_t **ppxTimerTaskTCBBuffer,
                                    StackType_t **ppxTimerTaskStackBuffer,
                                    configSTACK_DEPTH_TYPE *pulTimerTaskStackSize)
{
    static StaticTask_t xTimerTaskTCB;
    static StackType_t uxTimerTaskStack[configTIMER_TASK_STACK_DEPTH];

    *ppxTimerTaskTCBBuffer = &xTimerTaskTCB;
    *ppxTimerTaskStackBuffer = uxTimerTaskStack;
    *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

/*
 * vApplicationGetIdleTaskMemory - Required for static idle task allocation
 */
void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   configSTACK_DEPTH_TYPE *pulIdleTaskStackSize)
{
    static StaticTask_t xIdleTaskTCB;
    static StackType_t uxIdleTaskStack[configMINIMAL_STACK_SIZE];

    *ppxIdleTaskTCBBuffer = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = uxIdleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}
#endif /* configSUPPORT_STATIC_ALLOCATION */

/*
 * vApplicationStackOverflowHook
 */
#if (configCHECK_FOR_STACK_OVERFLOW > 0)
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    print("\r\n[PANIC] Stack overflow in task: %s\r\n", pcTaskName);
    taskDISABLE_INTERRUPTS();
    for (;;) {
        __asm__ volatile("wfi");
    }
}
#endif

/*
 * vAssertCalled - Assert handler
 */
void vAssertCalled(const char *pcFile, uint32_t ulLine)
{
    print("\r\n[ASSERT] %s:%u\r\n", pcFile, ulLine);
    taskDISABLE_INTERRUPTS();
    for (;;) {
        __asm__ volatile("wfi");
    }
}

/*============================================================================
 * Demo Tasks
 *============================================================================*/

#define BLINK_STACK_SIZE  512

TaskHandle_t xTask1Handle = NULL;
TaskHandle_t xTask2Handle = NULL;

/*
 * Task 1 - Periodic status output
 */
static void vTask1(void *pvParameters)
{
    uint32_t ulCounter = 0;

    uart_puts("[TASK1] Started\r\n");
    for (;;) {
        print("[Task1] Tick: %u, Counter: %u\r\n",
              (uint32_t)xTaskGetTickCount(), ulCounter++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

/*
 * Task 2 - Heartbeat with short period
 */
static void vTask2(void *pvParameters)
{
    uint32_t ulBeat = 0;

    uart_puts("[TASK2] Started\r\n");
    for (;;) {
        print("[Task2] Heartbeat #%u\r\n", ulBeat++);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

/*
 * Idle hook - executes WFI when no task is ready
 */
#if (configUSE_IDLE_HOOK == 1)
void vApplicationIdleHook(void)
{
    /* Enter WFI low-power state */
    __asm__ volatile("wfi");
}
#endif

/*============================================================================
 * Hardware Initialization
 *============================================================================*/

static void prvHardwareInit(void)
{
    /* 1. Initialize UART for early console output */
    uart_init();

    print("\r\n============================================\r\n");
    print("FreeRTOS v11.3.0 - Cortex-A76 (AArch64)\r\n");
    print("QEMU virt Platform - GICv3\r\n");
    print("============================================\r\n\r\n");

    /* 2. Probe for GICR base first (must happen before gicv3_init!) */
    {
        uint32_t gicd_typer = *(volatile uint32_t *)(GICD_BASE + 0x0008);
        print("[INIT] GICD_TYPER=0x%x  ITLines=%u  IDbits=%u\r\n",
              gicd_typer, (gicd_typer & 0x1F) + 1, ((gicd_typer >> 19) & 0x1F));
    }
    print("[INIT] Probing GICR... (safe scan with fault handler)\r\n");
    if (gicv3_probe_gicr() != 0) {
        print("[WARN] GICR probe failed, using fallback 0x%x\r\n",
              (uint32_t)g_gicr_base);
    }
    print("[INIT] GICR base = 0x%x\r\n", (uint32_t)g_gicr_base);

    /* 3. Initialize GICv3 interrupt controller */
    print("[INIT] Configuring GICv3...\r\n");
    gicv3_init();

    /* 3. Configure Timer PPI (INTID 30) in GIC */
    print("[INIT] Enabling timer PPI (INTID 30)...\r\n");
    gicv3_set_ppi_priority(TIMER_PPI_ID, 0xA0);
    gicv3_enable_ppi(TIMER_PPI_ID);

    /* 4. Initialize generic timer */
    print("[INIT] Initializing generic timer...\r\n");
    generic_timer_init();

    uint64_t freq = generic_timer_get_frequency();
    print("[INIT] Generic Timer frequency: %u Hz\r\n", (uint32_t)freq);
    print("[INIT] Tick rate: %u Hz\r\n", (uint32_t)configTICK_RATE_HZ);
    print("[INIT] Hardware initialization complete.\r\n\r\n");
}

/*============================================================================
 * boot_main - C entry point called from startup.S
 *============================================================================*/

void boot_main(void)
{
    /* Initialize all hardware before starting FreeRTOS */
    prvHardwareInit();

    /* Enable interrupts at CPU level (DAIF: unset I bit) */
    __asm__ volatile("msr DAIFClr, #2" ::: "memory");

    print("[BOOT] Creating tasks...\r\n");

    /* Create demo tasks */
    BaseType_t xResult;

    xResult = xTaskCreate(
        vTask1,
        "Task1",
        BLINK_STACK_SIZE,
        NULL,
        2,
        &xTask1Handle
    );
    if (xResult != pdPASS) {
        print("[ERROR] Failed to create Task1!\r\n");
        for (;;) { __asm__ volatile("wfi"); }
    }

    xResult = xTaskCreate(
        vTask2,
        "Task2",
        BLINK_STACK_SIZE,
        NULL,
        3,
        &xTask2Handle
    );
    if (xResult != pdPASS) {
        print("[ERROR] Failed to create Task2!\r\n");
        for (;;) { __asm__ volatile("wfi"); }
    }

    print("[BOOT] Starting FreeRTOS scheduler...\r\n\r\n");

    /* ---- Diagnostics: dump GIC/timer state before scheduler starts ---- */
    {
        uint64_t daif, pmr, sre, cntp_ctl, cntp_tval, cntpct;
        uint32_t igrpen1, igrpen0;
        __asm volatile ( "MRS %0, DAIF"            : "=r" (daif) );
        __asm volatile ( "MRS %0, S3_0_C4_C6_0"    : "=r" (pmr) );     /* ICC_PMR_EL1 */
        __asm volatile ( "MRS %0, S3_0_C12_C12_5"  : "=r" (sre) );     /* ICC_SRE_EL1 */
        __asm volatile ( "MRS %0, S3_0_C12_C12_7"  : "=r" (igrpen1) ); /* ICC_IGRPEN1_EL1 */
        __asm volatile ( "MRS %0, S3_0_C12_C12_6"  : "=r" (igrpen0) ); /* ICC_IGRPEN0_EL1 */
        __asm volatile ( "MRS %0, CNTP_CTL_EL0"    : "=r" (cntp_ctl) );
        __asm volatile ( "MRS %0, CNTP_TVAL_EL0"   : "=r" (cntp_tval) );
        __asm volatile ( "MRS %0, CNTPCT_EL0"      : "=r" (cntpct) );
        print("[DIAG] DAIF=0x%x PMR=0x%x SRE=0x%x IGRPEN1=0x%x IGRPEN0=0x%x\r\n",
              (uint32_t)daif, (uint32_t)pmr, (uint32_t)sre, igrpen1, igrpen0);
        print("[DIAG] CNTP_CTL=0x%x TVAL=%u CNTPCT=%u\r\n",
              (uint32_t)cntp_ctl, (uint32_t)cntp_tval, (uint32_t)cntpct);

        /* Read back GICR registers to verify PPI is actually enabled */
        uint32_t gicr_igroupr = *(volatile uint32_t *)(g_gicr_base + GICR_SGI_OFFSET + GICR_IGROUPR0);
        uint32_t gicr_isenable = *(volatile uint32_t *)(g_gicr_base + GICR_SGI_OFFSET + GICR_ISENABLER0);
        print("[DIAG] GICR(0x%x) IGROUPR0=0x%x ISENABLER0=0x%x (bit30=%s)\r\n",
              (uint32_t)g_gicr_base,
              gicr_igroupr, gicr_isenable,
              (gicr_isenable & (1u << 30)) ? "SET" : "CLEAR");
    }
    /* ---- End diagnostics ---- */

    uart_puts("[SCHED] Entering vTaskStartScheduler...\r\n");

    /* Start the scheduler - never returns */
    vTaskStartScheduler();

    /* Should never reach here */
    print("[ERROR] Scheduler returned!\r\n");
    for (;;) {
        __asm__ volatile("wfi");
    }
}
