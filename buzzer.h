#ifndef UART_H
#define UART_H

#include <stdint.h>

void buzzer_init(void);
void buzzer_play(uint16_t freq_hz, uint32_t duration_ms);
void buzzer_stop(void);
void buzzer_timer_tick_ms(void);

void uart_init(void);
void uart_send_char(char c);
void uart_send_string(const char* s);
int uart_receive_char_nb(void); // non-blocking, -1 if empty

#endif // UART_H