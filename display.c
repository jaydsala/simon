#include "display.h"
#include "display_macros.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#define DISP_LATCH_PORT PORTA
#define DISP_LATCH_PIN  1
#define DISP_DIGIT_PORT PORTA
#define DISP_DIGIT_LEFT_PIN  4
#define DISP_DIGIT_RIGHT_PIN 5
#define DIGIT_SELECT_ACTIVE_LOW 1

static volatile uint8_t left_pattern = DIGIT1_PATTERN_OFF;
static volatile uint8_t right_pattern = DIGIT2_PATTERN_OFF;
static volatile uint8_t active_digit = 0;

static void spi_init(void) {
    SPI0.CTRLA = SPI_ENABLE_bm | SPI_MASTER_bm | SPI_PRESC_DIV4_gc;
    PORTC.DIRSET = (1 << 2) | (1 << 0); // MOSI, SCK
}

static void latch_pulse(void) {
    DISP_LATCH_PORT.OUTSET = (1 << DISP_LATCH_PIN);
    DISP_LATCH_PORT.OUTCLR = (1 << DISP_LATCH_PIN);
}

/* Shift one byte to the 74HC595 via SPI.
   Wait for DRE before writing, then wait for transfer complete (RXCIF) before returning.
   This avoids latching a partially-shifted byte.
*/
static void shift_out_byte(uint8_t b) {
    // Wait until data register empty
    while (!(SPI0.INTFLAGS & SPI_DREIF_bm)) { }
    SPI0.DATA = b;
    // Wait until transfer complete (receive complete flag) to ensure the whole byte shifted out
    // Then read the DATA register to clear the flag (common XMEGA pattern).
#ifdef SPI_RXCIF_bm
    while (!(SPI0.INTFLAGS & SPI_RXCIF_bm)) { }
    (void)SPI0.DATA;
#else
    // Fallback: wait until DRE becomes set again (less ideal, but safe)
    while (!(SPI0.INTFLAGS & SPI_DREIF_bm)) { }
#endif
}

void display_init(void) {
    DISP_LATCH_PORT.DIRSET = (1 << DISP_LATCH_PIN);
    DISP_DIGIT_PORT.DIRSET = (1 << DISP_DIGIT_LEFT_PIN) | (1 << DISP_DIGIT_RIGHT_PIN);
    DISP_DIGIT_PORT.OUTSET = (1 << DISP_DIGIT_LEFT_PIN) | (1 << DISP_DIGIT_RIGHT_PIN); // deselect
    spi_init();
    left_pattern = DIGIT1_PATTERN_OFF;
    right_pattern = DIGIT2_PATTERN_OFF;
    active_digit = 0;
    // Force initial blank into the shift registers so we don't show residual "8"
    shift_out_byte(left_pattern);
    latch_pulse();
    shift_out_byte(right_pattern);
    latch_pulse();
}

void display_set(uint8_t left, uint8_t right) {
    uint8_t s = SREG; cli();
    left_pattern = left;
    right_pattern = right;
    SREG = s;
}

void display_off(void) {
    display_set(DIGIT1_PATTERN_OFF, DIGIT2_PATTERN_OFF);
}

void display_number(uint16_t value) {
    uint8_t tens = (value / 10) % 10;
    uint8_t ones = value % 10;
    const uint8_t canonical[10] = {
        0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F
    };
    uint8_t left_c = canonical[tens];
    uint8_t right_c = canonical[ones];
    uint8_t left_b = 0, right_b = 0;
    if (left_c & (1<<0)) left_b |= DIGIT1_Q_A;
    if (left_c & (1<<1)) left_b |= DIGIT1_Q_B;
    if (left_c & (1<<2)) left_b |= DIGIT1_Q_C;
    if (left_c & (1<<3)) left_b |= DIGIT1_Q_D;
    if (left_c & (1<<4)) left_b |= DIGIT1_Q_E;
    if (left_c & (1<<5)) left_b |= DIGIT1_Q_F;
    if (left_c & (1<<6)) left_b |= DIGIT1_Q_G;

    if (right_c & (1<<0)) right_b |= DIGIT2_Q_A;
    if (right_c & (1<<1)) right_b |= DIGIT2_Q_B;
    if (right_c & (1<<2)) right_b |= DIGIT2_Q_C;
    if (right_c & (1<<3)) right_b |= DIGIT2_Q_D;
    if (right_c & (1<<4)) right_b |= DIGIT2_Q_E;
    if (right_c & (1<<5)) right_b |= DIGIT2_Q_F;
    if (right_c & (1<<6)) right_b |= DIGIT2_Q_G;

    display_set(left_b, right_b);
}

/* Called from TCB0 ISR (1 ms). Keep very short. */
void display_isr(void) {
    if (DIGIT_SELECT_ACTIVE_LOW) {
        DISP_DIGIT_PORT.OUTSET = (1 << DISP_DIGIT_LEFT_PIN) | (1 << DISP_DIGIT_RIGHT_PIN);
    } else {
        DISP_DIGIT_PORT.OUTCLR = (1 << DISP_DIGIT_LEFT_PIN) | (1 << DISP_DIGIT_RIGHT_PIN);
    }

    if (active_digit == 0) {
        shift_out_byte((uint8_t)left_pattern);
        latch_pulse();
        if (DIGIT_SELECT_ACTIVE_LOW) DISP_DIGIT_PORT.OUTCLR = (1 << DISP_DIGIT_LEFT_PIN);
        else DISP_DIGIT_PORT.OUTSET = (1 << DISP_DIGIT_LEFT_PIN);
        active_digit = 1;
    } else {
        shift_out_byte((uint8_t)right_pattern);
        latch_pulse();
        if (DIGIT_SELECT_ACTIVE_LOW) DISP_DIGIT_PORT.OUTCLR = (1 << DISP_DIGIT_RIGHT_PIN);
        else DISP_DIGIT_PORT.OUTSET = (1 << DISP_DIGIT_RIGHT_PIN);
        active_digit = 0;
    }
}