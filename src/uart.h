/*
 * uart.h - PL011 UART driver for QEMU virt platform
 * UART base address: 0xD0000000
 */

#ifndef _UART_H_
#define _UART_H_

#include <stdint.h>
#include <stddef.h>

/*============================================================================
 * PL011 Register Map (offsets from UART_BASE)
 *============================================================================*/
#define UART_DR          0x000    /* Data Register (R/W) */
#define UART_RSR         0x004    /* Receive Status (R) / Error Clear (W) */
#define UART_FR          0x018    /* Flag Register */
#define UART_ILPR        0x020    /* IrDA Low-Power Counter (not used) */
#define UART_IBRD        0x024    /* Integer Baud Rate Divisor */
#define UART_FBRD        0x028    /* Fractional Baud Rate Divisor */
#define UART_LCR_H       0x02C    /* Line Control Register */
#define UART_CR          0x030    /* Control Register */
#define UART_IFLS        0x034    /* Interrupt FIFO Level Select */
#define UART_IMSC        0x038    /* Interrupt Mask Set/Clear */
#define UART_RIS         0x03C    /* Raw Interrupt Status */
#define UART_MIS         0x040    /* Masked Interrupt Status */
#define UART_ICR         0x044    /* Interrupt Clear */

/*------------------------------------------------------------------------------
 * UART_FR (Flag Register) bits
 *----------------------------------------------------------------------------*/
#define UART_FR_TXFF     (1 << 5)   /* TX FIFO Full */
#define UART_FR_RXFE     (1 << 4)   /* RX FIFO Empty */
#define UART_FR_BUSY     (1 << 3)   /* UART Busy */
#define UART_FR_TXFE     (1 << 7)   /* TX FIFO Empty */

/*------------------------------------------------------------------------------
 * UART_CR (Control Register) bits
 *----------------------------------------------------------------------------*/
#define UART_CR_UARTEN   (1 << 0)   /* UART Enable */
#define UART_CR_TXE      (1 << 8)   /* Transmit Enable */
#define UART_CR_RXE      (1 << 9)   /* Receive Enable */

/*------------------------------------------------------------------------------
 * UART_LCR_H (Line Control) bits
 *----------------------------------------------------------------------------*/
#define UART_LCR_WLEN_8  (3 << 5)   /* 8-bit word length */
#define UART_LCR_FEN     (1 << 4)   /* FIFO Enable */

/*============================================================================
 * Function Declarations
 *============================================================================*/
void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_write(const char *data, size_t len);
char uart_getc(void);
int  uart_has_char(void);
void uart_put_hex32(uint32_t val);
void uart_put_hex64(uint64_t val);

#endif /* _UART_H_ */
