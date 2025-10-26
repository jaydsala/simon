#include "initialisation.h"
#include "buzzer.h"
#include "display.h"
#include "timer.h"
#include "uart.h"
#include <avr/io.h>

void adc_init(void) {
    ADC0.CTRLC = ADC_REFSEL_1024MV_gc;
    ADC0.MUXPOS = ADC_MUXPOS_AIN2_gc;
    ADC0.CTRLA = ADC_ENABLE_bm;
    // clear flags
    ADC0.INTFLAGS = ADC_RESRDY_bm;
}


void button_init(void) {
    // Inputs
    PORTA.DIRCLR = (1 << 6) | (1 << 7); // PA6, PA7
    PORTB.DIRCLR = (1 << 4) | (1 << 5); // PB4, PB5

    // Enable pull-ups
    PORTA.PIN6CTRL = PORT_PULLUPEN_bm;
    PORTA.PIN7CTRL = PORT_PULLUPEN_bm;
    PORTB.PIN4CTRL = PORT_PULLUPEN_bm;
    PORTB.PIN5CTRL = PORT_PULLUPEN_bm;
}


void spi_init(void) {
   
    PORTC.DIRSET = (1 << 2) | (1 << 0); // PC2 MOSI, PC0 SCK


    SPI0.CTRLA = SPI_ENABLE_bm | SPI_MASTER_bm | SPI_PRESC_DIV4_gc;

}



void pwm_init(void) {
    buzzer_init();
}


void initialisation(void) {
    // Latch PA1
    PORTA.DIRSET = (1 << 1);

    // OE PB1 active-low -> drive LOW to enable outputs
    PORTB.DIRSET = (1 << 1);
    PORTB.OUTCLR = (1 << 1);

    // Digit selects PA4/PA5 active-low: set outputs and deselect (HIGH)
    PORTA.DIRSET = (1 << 4) | (1 << 5);
    PORTA.OUTSET = (1 << 4) | (1 << 5);

    // Pushbuttons: PA6, PA7, PB4, PB5 as inputs with pull-ups
    PORTA.DIRCLR = (1 << 6) | (1 << 7);
    PORTB.DIRCLR = (1 << 4) | (1 << 5);
    PORTA.PIN6CTRL = PORT_PULLUPEN_bm;
    PORTA.PIN7CTRL = PORT_PULLUPEN_bm;
    PORTB.PIN4CTRL = PORT_PULLUPEN_bm;
    PORTB.PIN5CTRL = PORT_PULLUPEN_bm;

    // ADC setup
    ADC0.CTRLC = ADC_REFSEL_1024MV_gc;
    ADC0.MUXPOS = ADC_MUXPOS_AIN2_gc;
    ADC0.CTRLA = ADC_ENABLE_bm;

    // SPI pins ensure outputs
    PORTC.DIRSET = (1 << 2) | (1 << 0);

    // initialize subsystems
    buzzer_init();
    display_init();
    timer_init();
    uart_init();
}