#include "uart.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#define UART_BAUD_RATE 9600

// RX circular buffer
#define RX_BUF_SIZE 128
static volatile char rx_buf[RX_BUF_SIZE];
static volatile uint8_t rx_head = 0, rx_tail = 0;

ISR(USART0_RXC_vect) {
    char c = USART0.RXDATAL;
    uint8_t next = (rx_head + 1) % RX_BUF_SIZE;
    if (next != rx_tail) {
        rx_buf[rx_head] = c;
        rx_head = next;
    }
}

void uart_init(void) {
    // TX: PB2, RX: PB3 (as example wiring for QUTy)
    PORTB.DIRSET = (1 << 2);
    PORTB.DIRCLR = (1 << 3);

    // Baud config (simple)
#ifdef F_CPU
    uint16_t baud = (uint16_t)((uint32_t)F_CPU / (16UL * UART_BAUD_RATE) - 1);
    USART0.BAUD = baud;
#else
    USART0.BAUD = (uint16_t)((16000000UL / (16UL * UART_BAUD_RATE)) - 1);
#endif

    USART0.CTRLB = USART_RXEN_bm | USART_TXEN_bm;
    USART0.CTRLA = USART_RXCIE_bm; // RX complete interrupt
    USART0.CTRLC = USART_CHSIZE_8BIT_gc | USART_PMODE_DISABLED_gc;
}

void uart_send_char(char c) {
    while (!(USART0.STATUS & USART_DREIF_bm));
    USART0.TXDATAL = c;
}

void uart_send_string(const char* s) {
    while (*s) uart_send_char(*s++);
}

int uart_receive_char_nb(void) {
    if (rx_tail == rx_head) return -1;
    int c = (int)rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % RX_BUF_SIZE;
    return c;
}