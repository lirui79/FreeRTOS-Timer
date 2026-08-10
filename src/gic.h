/*
 * gic.h - GICv3 Generic Interrupt Controller driver for Cortex-A76
 * GICD_BASE: 0x2F020000
 * GICR_BASE: runtime-discovered by gicv3_probe_gicr() → g_gicr_base
 */

#ifndef _GIC_H_
#define _GIC_H_

#include <stdint.h>

/*============================================================================
 * GIC Physical Addresses
 *============================================================================*/
#define GICD_BASE   0x2F020000UL   /* Distributor */

/* GICR base is discovered at runtime by gicv3_probe_gicr() */
extern uintptr_t g_gicr_base;

/*============================================================================
 * PPI Interrupt IDs
 *============================================================================*/
#define TIMER_PPI_ID             30    /* Non-secure EL1 physical timer */
#define VIRT_TIMER_PPI_ID        27    /* Virtual timer */

/*============================================================================
 * GICD Register Offsets (Distributor - shared across all CPUs)
 *============================================================================*/
#define GICD_CTLR                0x0000
#define GICD_TYPER               0x0008
#define GICD_IIDR                0x0018
#define GICD_IGROUPR(n)         (0x0080 + 4 * (n))     /* n = INTID / 32 */
#define GICD_ISENABLER(n)       (0x0100 + 4 * (n))
#define GICD_ICENABLER(n)       (0x0180 + 4 * (n))
#define GICD_ISPENDR(n)         (0x0200 + 4 * (n))
#define GICD_ICPENDR(n)         (0x0280 + 4 * (n))
#define GICD_ISACTIVER(n)       (0x0300 + 4 * (n))
#define GICD_ICACTIVER(n)       (0x0380 + 4 * (n))
#define GICD_IPRIORITYR(n)      (0x0400 + 4 * (n))     /* n = INTID / 4 */
#define GICD_ITARGETSR(n)       (0x0800 + 4 * (n))     /* n = INTID / 4 */
#define GICD_ICFGR(n)           (0x0C00 + 4 * (n))     /* n = INTID / 16 */
#define GICD_SGIR               0x0F00

/* GICD_CTLR bits */
#define GICD_CTLR_ENABLE_GRP0      (1 << 0)
#define GICD_CTLR_ENABLE_GRP1NS    (1 << 1)
#define GICD_CTLR_ENABLE_GRP1S     (1 << 2)
#define GICD_CTLR_ARE_S            (1 << 4)
#define GICD_CTLR_ARE_NS           (1 << 5)

/*============================================================================
 * GICR Register Offsets (Redistributor - per CPU)
 *
 * The GICv3 redistributor has TWO 64KB frames per PE:
 *   RD frame  (0x00000-0x0FFFF): CTLR, TYPER, WAKER etc.
 *   SGI frame (0x10000-0x1FFFF): IGROUPR0, ISENABLER0, IPRIORITYR etc.
 *
 * Registers marked [RD] use g_gicr_base + offset directly.
 * Registers marked [SGI] must add GICR_SGI_OFFSET first.
 *============================================================================*/
#define GICR_SGI_OFFSET         0x10000
#define GICR_CTLR               0x0000    /* [RD] */
#define GICR_IIDR               0x0004    /* [RD] */
#define GICR_TYPER              0x0008    /* [RD] */
#define GICR_WAKER              0x0014    /* [RD] */
#define GICR_IGROUPR0           0x0080    /* [SGI] */
#define GICR_ISENABLER0         0x0100    /* [SGI] */
#define GICR_ICENABLER0         0x0180    /* [SGI] */
#define GICR_IPRIORITYR(n)      (0x0400 + (n))  /* [SGI] byte offset per INTID */

/*============================================================================
 * GIC CPU Interface (System Registers accessed via MRS/MSR)
 *============================================================================*/

/* ICC_SRE_EL1: System Register Enable */
#define ICC_SRE_EL1_SRE          (1 << 0)   /* Enable system register interface */
#define ICC_SRE_EL1_DFB          (1 << 1)   /* Disable FIQ bypass */
#define ICC_SRE_EL1_DIB          (1 << 2)   /* Disable IRQ bypass */

/* ICC_PMR_EL1: Priority Mask - lower value = higher priority */
#define GIC_PRIORITY_MASK_DEFAULT    0xFF   /* Allow all priorities */

/* ICC_IGRPEN1_EL1: Interrupt Group 1 Enable */
#define ICC_IGRPEN1_EL1_ENABLE  (1 << 0)

/*============================================================================
 * Function Declarations
 *============================================================================*/
int  gicv3_probe_gicr(void);       /* Must be called before gicv3_init() */
void gicv3_init(void);
void gicv3_enable_ppi(uint32_t ppi_id);
void gicv3_disable_ppi(uint32_t ppi_id);
void gicv3_set_ppi_priority(uint32_t ppi_id, uint8_t priority);
uint32_t gicv3_acknowledge_irq(void);
void gicv3_end_of_irq(uint32_t irq_id);

#endif /* _GIC_H_ */
