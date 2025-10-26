#include "timer.h"
#include "display.h"
#include "buzzer.h"
#include <avr/io.h>
#include <avr/interrupt.h>

volatile uint32_t ms_ticks = 0;

void timer_init(void) {
    cli();

#ifdef F_CPU
    const uint32_t presc = 2UL;
    uint32_t ccmp = (F_CPU / (presc * 1000UL));
    if (ccmp > 0) ccmp -= 1;
    if (ccmp > 0xFFFFu) ccmp = 0xFFFFu;
    TCB0.CCMP = (uint16_t)ccmp;
#else
    TCB0.CCMP = (uint16_t)((16000000UL / (2UL * 1000UL)) - 1);
#endif

    TCB0.INTCTRL = TCB_CAPT_bm;
    TCB0.CTRLA = TCB_CLKSEL_DIV2_gc | TCB_ENABLE_bm;

    sei();
}

ISR(TCB0_INT_vect) {
    TCB0.INTFLAGS = TCB_CAPT_bm;
    ms_ticks++;
    display_isr();
    buzzer_timer_tick_ms();
}

uint32_t timer_get_ms(void) {
    uint32_t s = ms_ticks;
    return s;
}

void timer_tick_service(void) {
    // empty: all tick-driven services are handled in ISR
}