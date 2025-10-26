#ifndef UART_H
#define UART_H

#include <stdint.h>

// Initialise UART hardware at default baud rate (e.g., 9600).
void uart_init(void);

// Send a single character over UART.
void uart_send_char(char c);

// Send a string (null-terminated) over UART.
void uart_send_string(const char* str);

// Receive a single character (blocking).
int uart_receive_char_nb(void);

void uart_rx_isr(void);

#endif
