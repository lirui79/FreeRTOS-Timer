/*
 * gic.c - GICv3 driver implementation for Cortex-A76
 *
 * Discovers the GIC Redistributor base address at runtime because
 * the offset from GICD to GICR varies across platforms.
 */

#include "gic.h"
#include "uart.h"

/*============================================================================
 * Runtime-discovered GICR base address
 *============================================================================*/
uintptr_t g_gicr_base = 0;

/*------------------------------------------------------------------------------
 * Helper: 32-bit MMIO read/write at absolute addresses
 *----------------------------------------------------------------------------*/
static inline uint32_t mmio_read32(uintptr_t addr)
{
    uint32_t v;
    __asm__ volatile("" ::: "memory");
    v = *(volatile uint32_t *)addr;
    __asm__ volatile("" ::: "memory");
    return v;
}

static inline void mmio_write32(uintptr_t addr, uint32_t value)
{
    __asm__ volatile("" ::: "memory");
    *(volatile uint32_t *)addr = value;
    __asm__ volatile("" ::: "memory");
}

/*------------------------------------------------------------------------------
 * GICD helpers – always use the fixed GICD_BASE
 *----------------------------------------------------------------------------*/
static inline uint32_t gicd_read(uint32_t offset)
{
    return mmio_read32(GICD_BASE + offset);
}

static inline void gicd_write(uint32_t offset, uint32_t value)
{
    mmio_write32(GICD_BASE + offset, value);
}

/*------------------------------------------------------------------------------
 * GICR helpers – use the discovered g_gicr_base
 *----------------------------------------------------------------------------*/
static inline uint32_t gicr_read(uint32_t offset)
{
    return mmio_read32(g_gicr_base + offset);
}

static inline void gicr_write(uint32_t offset, uint32_t value)
{
    mmio_write32(g_gicr_base + offset, value);
}

/* SGI frame accessors: the SGI/PPI config registers (IGROUPR0,
 * ISENABLER0, IPRIORITYR etc.) live at g_gicr_base + 0x10000. */
static inline uint32_t gicr_sgi_read(uint32_t offset)
{
    return mmio_read32(g_gicr_base + GICR_SGI_OFFSET + offset);
}

static inline void gicr_sgi_write(uint32_t offset, uint32_t value)
{
    mmio_write32(g_gicr_base + GICR_SGI_OFFSET + offset, value);
}

/*------------------------------------------------------------------------------
 * CPU Interface system register helpers (ICC_*_EL1)
 *----------------------------------------------------------------------------*/
static inline uint32_t read_icc_sre_el1(void)
{
    uint64_t val;
    __asm__ volatile("mrs %0, S3_0_C12_C12_5" : "=r" (val)); /* ICC_SRE_EL1 */
    return (uint32_t)val;
}

static inline void write_icc_sre_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C12_C12_5, %0" :: "r" ((uint64_t)val));
}

static inline void write_icc_pmr_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C4_C6_0, %0" :: "r" ((uint64_t)val));
}

static inline void write_icc_igrpen1_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C12_C12_7, %0" :: "r" ((uint64_t)val));
}

static inline uint32_t read_icc_iar1_el1(void)
{
    uint64_t val;
    __asm__ volatile("mrs %0, S3_0_C12_C12_0" : "=r" (val)); /* ICC_IAR1_EL1 */
    return (uint32_t)val;
}

static inline void write_icc_eoir1_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C12_C12_1, %0" :: "r" ((uint64_t)val));
}

static inline void write_icc_ctlr_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C12_C12_4, %0" :: "r" ((uint64_t)val));
}

static inline void write_icc_bpr1_el1(uint32_t val)
{
    __asm__ volatile("msr S3_0_C12_C12_3, %0" :: "r" ((uint64_t)val));
}

/*============================================================================
 * External: safe probe exception vector table (probe_handler.S)
 *============================================================================*/
extern char probe_vector_table[];

/*============================================================================
 * Minimal hex-print helper for probe diagnostics
 *============================================================================*/
static void probe_print_hex(uint32_t val)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int i = 7; i >= 0; i--)
        uart_putc(hex[(val >> (i * 4)) & 0xF]);
}

/*============================================================================
 * Safe probe helpers – use x18 as data-abort fault flag
 *
 * These are only valid while probe_vector_table is installed at VBAR_EL1.
 * The handler in probe_handler.S saves/restores x9,x10 on the stack,
 * then sets x18=1 on data abort and skips the faulting instruction
 * via ELR_EL1 += 4.  We also declare x9,x10 clobbered so the compiler
 * does not cache live values in those registers across the inline asm.
 *============================================================================*/

static inline int safe_read32(uintptr_t addr, uint32_t *out)
{
    uint64_t fault;
    uint32_t val;
    __asm__ volatile(
        "mov x18, xzr\n\t"
        "ldr %w[val], [%[addr]]\n\t"
        "mov %[fault], x18\n\t"
        : [fault] "=r"(fault), [val] "=&r"(val)
        : [addr] "r"(addr)
        : "x9", "x10", "x18", "memory"
    );
    *out = val;
    return (fault == 0) ? 0 : -1;
}

static inline int safe_write32(uintptr_t addr, uint32_t value)
{
    uint64_t fault;
    __asm__ volatile(
        "mov x18, xzr\n\t"
        "str %w[val], [%[addr]]\n\t"
        "mov %[fault], x18\n\t"
        : [fault] "=r"(fault)
        : [val] "r"(value), [addr] "r"(addr)
        : "x9", "x10", "x18", "memory"
    );
    return (fault == 0) ? 0 : -1;
}

/*------------------------------------------------------------------------------
 * gicv3_probe_gicr – Discover the real GICR RD-frame base address
 *
 * Installs a temporary exception vector table that catches data aborts
 * and signals them via x18.  Then scans candidate GICR offsets from
 * GICD_BASE.  Validation: (a) GICR_TYPER is plausible, (b) WAKER
 * wake-up works.  We do NOT test SGI-frame registers here because
 * they live at candidate + 0x10000 (separate 64KB frame).
 *
 * Range: offset 0x10000 .. 0x200000 in 0x10000 (64KB) steps.
 *----------------------------------------------------------------------------*/
int gicv3_probe_gicr(void)
{
    uint64_t old_vbar, saved_x18;
    uintptr_t vbar_addr = (uintptr_t)probe_vector_table;

    /* Save original exception vector and x18 */
    __asm__ volatile("mrs %0, vbar_el1" : "=r"(old_vbar));
    __asm__ volatile("mov %0, x18" : "=r"(saved_x18));

    if (vbar_addr & 0x7FF) {
        __asm__ volatile("mov x18, %0" :: "r"(saved_x18));
        g_gicr_base = GICD_BASE + 0x00100000;
        return -1;
    }

    /* Install safe probe vector table */
    __asm__ volatile("msr vbar_el1, %0" :: "r"(vbar_addr));
    __asm__ volatile("isb" ::: "memory");

    uart_puts("[PROBE] Scanning GICR candidates...\r\n");

    int found = 0;

    for (uint32_t off = 0x10000; off <= 0x200000; off += 0x10000)
    {
        uintptr_t cand = GICD_BASE + off;
        uint32_t typer_lo, typer_hi, waker;

        /* (a) Read GICR_TYPER (64-bit at offset 0x0008) */
        if (safe_read32(cand + 0x0008, &typer_lo) != 0) continue;
        if (safe_read32(cand + 0x000C, &typer_hi) != 0) continue;

        if ((typer_lo == 0x00000000U && typer_hi == 0x00000000U) ||
            (typer_lo == 0xFFFFFFFFU && typer_hi == 0xFFFFFFFFU))
            continue;

        uart_puts("[PROBE] off=0x");
        probe_print_hex(off);
        uart_puts(" TYPER=");
        probe_print_hex(typer_hi);
        probe_print_hex(typer_lo);

        /* (b) Wake redistributor – WAKER is in the RD frame */
        if (safe_read32(cand + GICR_WAKER, &waker) != 0) {
            uart_puts(" WAKER-RD-FAULT\r\n");
            continue;
        }

        /* This is a functioning GICR – accept it */
        uart_puts(" → FOUND\r\n");
        g_gicr_base = cand;
        found = 1;
        break;
    }

    /* Restore original exception vector and x18 */
    __asm__ volatile("msr vbar_el1, %0" :: "r"(old_vbar));
    __asm__ volatile("isb" ::: "memory");
    __asm__ volatile("mov x18, %0" :: "r"(saved_x18));

    if (found) return 0;

    uart_puts("[PROBE] No GICR found in scan range.\r\n");
    g_gicr_base = GICD_BASE + 0x00100000;
    return -1;
}

/*------------------------------------------------------------------------------
 * gicv3_init - Full GICv3 initialization sequence
 *
 * Precondition: gicv3_probe_gicr() must have been called first.
 *----------------------------------------------------------------------------*/
void gicv3_init(void)
{
    uint32_t ctlr;

    /* ---- Step 1: Distributor initialization ---- */
    gicd_write(GICD_CTLR, 0);
    __asm__ volatile("dsb sy" ::: "memory");

    /* Set ARE (Affinity Routing Enable) for NS and S */
    ctlr = gicd_read(GICD_CTLR);
    ctlr |= GICD_CTLR_ARE_S | GICD_CTLR_ARE_NS;
    gicd_write(GICD_CTLR, ctlr);

    /* Enable Group 0, Group 1 Non-secure, Group 1 Secure */
    ctlr = gicd_read(GICD_CTLR);
    ctlr |= GICD_CTLR_ENABLE_GRP0 | GICD_CTLR_ENABLE_GRP1NS | GICD_CTLR_ENABLE_GRP1S;
    gicd_write(GICD_CTLR, ctlr);
    __asm__ volatile("dsb sy" ::: "memory");

    /* ---- Step 2: Redistributor initialization ---- */
    /* Wake up redistributor (clear ProcessorSleep bit 1) */
    gicr_write(GICR_WAKER, gicr_read(GICR_WAKER) & ~(1u << 1));

    /* Wait for ChildrenAsleep to clear (bit 2) */
    for (int timeout = 1000000; timeout > 0; timeout--) {
        if ((gicr_read(GICR_WAKER) & (1u << 2)) == 0)
            break;
        __asm__ volatile("nop");
    }
    __asm__ volatile("dsb sy" ::: "memory");

    /* ---- Step 3: CPU Interface initialization ---- */
    write_icc_sre_el1(ICC_SRE_EL1_SRE | ICC_SRE_EL1_DFB | ICC_SRE_EL1_DIB);
    __asm__ volatile("isb" ::: "memory");

    /* Set priority mask to allow all priorities */
    write_icc_pmr_el1(GIC_PRIORITY_MASK_DEFAULT);

    /* Set binary point for Group 1 interrupts.
     * Note: ICC_BPR1_EL1 cannot be less than ICC_BPR0_EL1 (GICv3 spec).
     * In NS-EL1, ICC_BPR0_EL1 is inaccessible so BPR1 is effectively
     * clamped to hardware default.  configUNIQUE_INTERRUPT_PRIORITIES=16
     * allows portMAX_BINARY_POINT_VALUE=3 to match. */
    write_icc_bpr1_el1(0);

    /* Enable Group 1 interrupts (Non-secure) in CPU interface */
    write_icc_igrpen1_el1(ICC_IGRPEN1_EL1_ENABLE);

    /* Enable Group 0 interrupts */
    __asm__ volatile("msr S3_0_C12_C12_6, %0" :: "r" (1ULL));

    /* Set EOI mode: 0 = combined priority drop + deactivation */
    write_icc_ctlr_el1(0);

    __asm__ volatile("dsb sy" ::: "memory");
    __asm__ volatile("isb" ::: "memory");
}

/*------------------------------------------------------------------------------
 * gicv3_enable_ppi - Enable a Private Peripheral Interrupt
 *----------------------------------------------------------------------------*/
void gicv3_enable_ppi(uint32_t ppi_id)
{
    if (ppi_id < 16 || ppi_id > 31)
        return;

    gicr_sgi_write(GICR_IGROUPR0, gicr_sgi_read(GICR_IGROUPR0) | (1u << ppi_id));
    gicr_sgi_write(GICR_ISENABLER0, (1u << ppi_id));
    __asm__ volatile("dsb sy" ::: "memory");
}

/*------------------------------------------------------------------------------
 * gicv3_disable_ppi - Disable a Private Peripheral Interrupt
 *----------------------------------------------------------------------------*/
void gicv3_disable_ppi(uint32_t ppi_id)
{
    if (ppi_id < 16 || ppi_id > 31)
        return;

    gicr_sgi_write(GICR_ICENABLER0, (1u << ppi_id));
    __asm__ volatile("dsb sy" ::: "memory");
}

/*------------------------------------------------------------------------------
 * gicv3_set_ppi_priority - Set priority for a PPI
 *----------------------------------------------------------------------------*/
void gicv3_set_ppi_priority(uint32_t ppi_id, uint8_t priority)
{
    if (ppi_id > 31)
        return;

    volatile uint8_t *pri = (volatile uint8_t *)(g_gicr_base + GICR_SGI_OFFSET + GICR_IPRIORITYR(ppi_id));
    *pri = priority;
    __asm__ volatile("dsb sy" ::: "memory");
}

/*------------------------------------------------------------------------------
 * gicv3_acknowledge_irq - Read ICC_IAR1_EL1 to acknowledge interrupt
 *----------------------------------------------------------------------------*/
uint32_t gicv3_acknowledge_irq(void)
{
    return read_icc_iar1_el1();
}

/*------------------------------------------------------------------------------
 * gicv3_end_of_irq - Write ICC_EOIR1_EL1 to signal end of interrupt
 *----------------------------------------------------------------------------*/
void gicv3_end_of_irq(uint32_t irq_id)
{
    write_icc_eoir1_el1(irq_id);
}
