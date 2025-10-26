#include "buzzer.h"
#include <avr/io.h>
#include <avr/interrupt.h>

/*
 buzzer.c - TCA0 PWM on PB0 (WO0).
 - Attempts to route TCA0 WO0 -> PORTB (PB0) when the header defines the routing macros.
 - Uses guarded #ifdefs so it compiles on toolchains that don't define the exact macro names.
 - Non-blocking: buzzer_timer_tick_ms() should be called from a 1 ms tick ISR (already done in timer.c).
*/

#ifndef NULL
#define NULL ((void*)0)
#endif

static volatile uint32_t buzzer_ticks_remaining_ms = 0;
static volatile uint8_t buzzer_active = 0;

void buzzer_init(void) {
    // Make PB0 an output (WO0)
    PORTB.DIRSET = (1 << 0);

    // Try to route TCA0 WO0 to PORTB if the toolchain provides a PORTMUX macro.
    // There are different macro names across device headers; test several common ones.
#if defined(PORTMUX_TCA0_PORTB_gc)
    PORTMUX.TCAROUTEA = PORTMUX_TCA0_PORTB_gc;
#elif defined(PORTMUX_TCA0_PORTB)
    PORTMUX.TCAROUTEA = PORTMUX_TCA0_PORTB;
#elif defined(PORTMUX_TCA0_ALT1_gc)
    PORTMUX.TCAROUTEA = PORTMUX_TCA0_ALT1_gc;
#elif defined(PORTMUX_TCA0_DEFAULT_gc)
    /* keep default */
#elif defined(PORTMUX)
    /* PORTMUX exists, but specific TCA0->PORTB macro not exposed; skip */
#else
    /* No PORTMUX in headers: assume default routing is correct for this MCU */
#endif

    // Ensure TCA0 is stopped and compare output disabled initially
    TCA0.SINGLE.CTRLA &= ~TCA_SINGLE_ENABLE_bm;
    TCA0.SINGLE.CTRLB &= ~TCA_SINGLE_CMP0EN_bm;
}

/* Configure TCA0 for PWM on WO0 for the requested frequency (Hz). */
static void tca0_config_pwm(uint16_t freq_hz) {
    if (freq_hz == 0) return;

#ifdef F_CPU
    uint32_t per = (uint32_t)F_CPU / (uint32_t)freq_hz;
    if (per == 0) per = 1;
    per = per - 1;
#else
    uint32_t per = (16000000UL / (uint32_t)freq_hz) - 1;
#endif
    if (per > 0xFFFFu) per = 0xFFFFu;

    // Stop TCA0 while configuring
    TCA0.SINGLE.CTRLA &= ~TCA_SINGLE_ENABLE_bm;

    // Set period and compare (50% duty)
    TCA0.SINGLE.PER = (uint16_t)per;
    TCA0.SINGLE.CMP0 = (uint16_t)(per / 2);

    // Enable compare output (WO0)
    TCA0.SINGLE.CTRLB |= TCA_SINGLE_CMP0EN_bm;

    // Start TCA0 with DIV1 clock for best resolution
    TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV1_gc | TCA_SINGLE_ENABLE_bm;
}

/* Stop PWM output on WO0 */
static void tca0_stop_pwm(void) {
    // Disable compare output
    TCA0.SINGLE.CTRLB &= ~TCA_SINGLE_CMP0EN_bm;
    // Stop timer
    TCA0.SINGLE.CTRLA &= ~TCA_SINGLE_ENABLE_bm;
    // Drive PB0 low to ensure silence
    PORTB.OUTCLR = (1 << 0);
}

void buzzer_play(uint16_t freq_hz, uint32_t duration_ms) {
    if (freq_hz == 0 || duration_ms == 0) return;

    // Program TCA0 and enable output
    tca0_config_pwm(freq_hz);

    buzzer_ticks_remaining_ms = duration_ms;
    buzzer_active = 1;
}

void buzzer_stop(void) {
    buzzer_active = 0;
    buzzer_ticks_remaining_ms = 0;
    tca0_stop_pwm();
}

/* Called from periodic 1 ms tick (TCB0 ISR) */
void buzzer_timer_tick_ms(void) {
    if (buzzer_active && buzzer_ticks_remaining_ms > 0) {
        --buzzer_ticks_remaining_ms;
        if (buzzer_ticks_remaining_ms == 0) {
            buzzer_stop();
        }
    }
}