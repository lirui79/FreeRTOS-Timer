/*
 * uart.c - PL011 UART driver implementation
 * UART_BASE: 0xD0000000
 *
 * Baud rate: 115200, 8N1, FIFO enabled
 */

#include "uart.h"

#define UART_BASE  0xD0000000UL

/* Register access macros */
#define UART_REG(offset)  (*(volatile uint32_t *)(UART_BASE + (offset)))

/*------------------------------------------------------------------------------
 * uart_init - Initialize PL011 UART at 115200 baud, 8N1 with FIFO
 *
 * Baud rate calculation (assuming 24 MHz UARTCLK):
 *   BRD = UARTCLK / (16 * BaudRate)
 *       = 24,000,000 / (16 * 115,200)
 *       = 13.0208...
 *   IBRD = 13, FBRD = floor(0.0208 * 64 + 0.5) = 1
 *----------------------------------------------------------------------------*/
void uart_init(void)
{
    uint32_t temp;

    /* Disable UART before configuration */
    UART_REG(UART_CR) = 0;

    /* Set baud rate: 115200 @ 24 MHz UARTCLK */
    UART_REG(UART_IBRD) = 13;      /* Integer part */
    UART_REG(UART_FBRD) = 1;       /* Fractional part (0.0208 * 64 + 0.5 = 1) */

    /* Line control: 8-bit word, FIFO enabled, no parity, 1 stop bit */
    UART_REG(UART_LCR_H) = UART_LCR_WLEN_8 | UART_LCR_FEN;

    /* Clear all interrupts */
    UART_REG(UART_ICR) = 0x7FF;

    /* Enable UART, TX, RX */
    UART_REG(UART_CR) = UART_CR_UARTEN | UART_CR_TXE | UART_CR_RXE;
}

/*------------------------------------------------------------------------------
 * uart_putc - Output a single character (blocking)
 *----------------------------------------------------------------------------*/
void uart_putc(char c)
{
    /* Handle newline to CRLF conversion */
    if (c == '\n') {
        uart_putc('\r');
    }

    /* Wait until TX FIFO is not full */
    while (UART_REG(UART_FR) & UART_FR_TXFF) {
        __asm__ volatile("nop");
    }

    UART_REG(UART_DR) = (uint32_t)c;
}

/*------------------------------------------------------------------------------
 * uart_puts - Output a null-terminated string
 *----------------------------------------------------------------------------*/
void uart_puts(const char *s)
{
    while (*s) {
        uart_putc(*s++);
    }
}

/*------------------------------------------------------------------------------
 * uart_write - Write a buffer of given length
 *----------------------------------------------------------------------------*/
void uart_write(const char *data, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        uart_putc(data[i]);
    }
}

/*------------------------------------------------------------------------------
 * uart_getc - Read a single character (blocking)
 *----------------------------------------------------------------------------*/
char uart_getc(void)
{
    /* Wait until RX FIFO is not empty */
    while (UART_REG(UART_FR) & UART_FR_RXFE) {
        __asm__ volatile("nop");
    }
    return (char)(UART_REG(UART_DR) & 0xFF);
}

/*------------------------------------------------------------------------------
 * uart_has_char - Check if a character is available for reading
 * Returns: 1 if character available, 0 otherwise
 *----------------------------------------------------------------------------*/
int uart_has_char(void)
{
    return !(UART_REG(UART_FR) & UART_FR_RXFE);
}

/*------------------------------------------------------------------------------
 * uart_put_hex32 - Print 32-bit hex value (8 digits)
 *----------------------------------------------------------------------------*/
void uart_put_hex32(uint32_t val)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int i = 7; i >= 0; i--)
        uart_putc(hex[(val >> (i * 4)) & 0xF]);
}

/*------------------------------------------------------------------------------
 * uart_put_hex64 - Print 64-bit hex value (16 digits)
 *----------------------------------------------------------------------------*/
void uart_put_hex64(uint64_t val)
{
    uart_put_hex32((uint32_t)(val >> 32));
    uart_put_hex32((uint32_t)val);
}
