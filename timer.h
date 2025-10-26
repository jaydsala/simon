#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

void timer_init(void);
void timer_tick_service(void); // optional service called from main if needed
uint32_t timer_get_ms(void);

#endif // TIMER_H