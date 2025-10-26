#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

// Initialise display hardware (set segment/digit pins as outputs).
void display_init(void);


void display_set(uint8_t left_byte, uint8_t right_byte);

void display_off(void);
void display_number(uint16_t value);


void display_isr(void);


#endif
