#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "initialisation.h"
#include "display.h"
#include "timer.h"
#include "buzzer.h"
#include "uart.h"
#include "display_macros.h"

/* Student info */
#ifndef STUDENT_NUMBER_HEX
#define STUDENT_NUMBER_HEX 0x12550914u
#endif
#ifndef STUDENT_XY
#define STUDENT_XY 14
#endif

#define LFSR_MASK 0xE2025CABu

/* Application constants */
#define MAX_NAME_LEN 20
#define MAX_SCORES 5

/* Forward declarations for buzzer functions (ensure no implicit decl warnings even if header issues) */
void buzzer_play(uint16_t freq_hz, uint32_t duration_ms);
void buzzer_stop(void);

/* Game states */
typedef enum {
    STATE_IDLE,
    STATE_PLAYBACK,      // Simon is playing the sequence
    STATE_USER_INPUT,    // Waiting for user to reproduce sequence
    STATE_SUCCESS,
    STATE_FAIL,
    STATE_ENTER_NAME
} game_state_t;

/* Globals */
static volatile uint32_t stream_state;
static volatile uint32_t pending_seed = 0;
static volatile uint8_t pending_seed_set = 0;
static volatile uint32_t game_start_state;

static game_state_t state = STATE_IDLE;
static uint16_t sequence_length = 1;
static uint16_t user_index = 0;

/* Button debouncing structure */
#define DEBOUNCE_MS 20
typedef struct {
    uint8_t port; // 0 = A, 1 = B
    uint8_t bit;
    uint8_t stable; // 1 = released, 0 = pressed
    uint8_t last_raw;
    uint32_t last_change_ms;
    uint8_t pressed_event; // set to 1 when a new press occurs
    uint32_t press_time_ms;
} button_t;
static button_t buttons[4];

static void buttons_init(void) {
    // BUTTON0->PA6, BUTTON1->PA7, BUTTON2->PB4, BUTTON3->PB5
    buttons[0] = (button_t){ .port=0, .bit=6, .stable=1, .last_raw=1, .last_change_ms=0, .pressed_event=0 };
    buttons[1] = (button_t){ .port=0, .bit=7, .stable=1, .last_raw=1, .last_change_ms=0, .pressed_event=0 };
    buttons[2] = (button_t){ .port=1, .bit=4, .stable=1, .last_raw=1, .last_change_ms=0, .pressed_event=0 };
    buttons[3] = (button_t){ .port=1, .bit=5, .stable=1, .last_raw=1, .last_change_ms=0, .pressed_event=0 };
}

static inline uint8_t read_raw_button(const button_t *b) {
    if (b->port == 0) return (VPORTA.IN & (1 << b->bit)) ? 1 : 0;
    return (VPORTB.IN & (1 << b->bit)) ? 1 : 0;
}

static void buttons_sample(void) {
    uint32_t now = timer_get_ms();
    for (int i = 0; i < 4; ++i) {
        uint8_t raw = read_raw_button(&buttons[i]);
        if (raw != buttons[i].last_raw) {
            buttons[i].last_raw = raw;
            buttons[i].last_change_ms = now;
        } else {
            if ((now - buttons[i].last_change_ms) >= DEBOUNCE_MS) {
                if (buttons[i].stable != raw) {
                    buttons[i].stable = raw;
                    if (raw == 0) {
                        // pressed
                        buttons[i].pressed_event = 1;
                        buttons[i].press_time_ms = now;
                    }
                }
            }
        }
    }
}

/* LFSR: accepts volatile pointer (so passing &stream_state is OK) */
static inline uint8_t lfsr_next_and_step(volatile uint32_t *stateptr) {
    uint32_t bit = (*stateptr) & 1u;
    *stateptr = (*stateptr) >> 1;
    if (bit) *stateptr ^= LFSR_MASK;
    return (uint8_t)(*stateptr & 0x03u);
}

/* Playback controller (non-blocking) */
typedef struct {
    volatile uint32_t temp_state;
    uint16_t index;
    uint8_t substate; // 0 = idle, 1 = active (tone on), 2 = off (silence)
    uint8_t current_step;
    uint32_t phase_start_ms;
    uint16_t active_ms;
    uint16_t off_ms;
    uint8_t running;
} playback_t;
static playback_t playback;

/* Utilities for frequencies */
static int octave_shift = 0;
static uint16_t compute_tone_for_step(uint8_t step) {
    int xy = STUDENT_XY;
    int base = 400 + xy; // 4xy
    double factor;
    switch (step) {
        case 0: factor = pow(2.0, -5.0/12.0); break;
        case 1: factor = pow(2.0, -8.0/12.0); break;
        case 2: factor = 1.0; break;
        case 3: factor = pow(2.0, -17.0/12.0); break;
        default: factor = 1.0;
    }
    double freq = (double)base * factor * pow(2.0, octave_shift);
    if (freq < 20.0) freq = 20.0;
    if (freq > 20000.0) freq = 20000.0;
    return (uint16_t)(freq + 0.5);
}

/* Potentiometer sampling (non-blocking). We keep last value. */
static uint16_t last_pot_ms = 250;
static uint32_t last_adc_ms = 0;
static void update_pot_if_needed(void) {
    uint32_t now = timer_get_ms();
    if ((now - last_adc_ms) >= 50) {
        // Trigger ADC; non-blocking: start conversion and update result when ready
        ADC0.COMMAND = ADC_START_IMMEDIATE_gc;
        last_adc_ms = now;
    }
    if (ADC0.INTFLAGS & ADC_RESRDY_bm) {
        uint16_t adc = (uint16_t)(ADC0.RESULT & 0x0FFFu);
        last_pot_ms = 250 + ((uint32_t)adc * (2000 - 250) / 4095u);
    }
}

/* display helper to show step */
static void show_step(uint8_t step) {
    switch (step) {
        case 0: display_set(DIGIT1_PATTERN_EF, DIGIT2_PATTERN_OFF); break;
        case 1: display_set(DIGIT1_PATTERN_BC, DIGIT2_PATTERN_OFF); break;
        case 2: display_set(DIGIT1_PATTERN_OFF, DIGIT2_PATTERN_EF); break;
        case 3: display_set(DIGIT1_PATTERN_OFF, DIGIT2_PATTERN_BC); break;
        default: display_off(); break;
    }
}

/* start playback run (non-blocking) */
static void playback_start(void) {
    playback.temp_state = game_start_state;
    playback.index = 0;
    playback.substate = 1; // start with active portion
    playback.running = 1;
    playback.active_ms = last_pot_ms / 2;
    playback.off_ms = last_pot_ms - playback.active_ms;
    // generate first step
    playback.current_step = lfsr_next_and_step(&playback.temp_state);
    show_step(playback.current_step);
    buzzer_play(compute_tone_for_step(playback.current_step), playback.active_ms);
    playback.phase_start_ms = timer_get_ms();
}

/* playback tick: called repeatedly from game_tick */
static void playback_tick(void) {
    if (!playback.running) return;
    uint32_t now = timer_get_ms();
    if (playback.substate == 1) {
        // active
        if ((now - playback.phase_start_ms) >= playback.active_ms) {
            // go to off
            display_off();
            // buzzer will stop by its own ms tick (it was programmed for active_ms)
            playback.phase_start_ms = now;
            playback.substate = 2;
        }
    } else if (playback.substate == 2) {
        if ((now - playback.phase_start_ms) >= playback.off_ms) {
            playback.index++;
            if (playback.index >= sequence_length) {
                // finished playback
                playback.running = 0;
                playback.substate = 0;
                // transition to user input
                state = STATE_USER_INPUT;
                user_index = 0;
                return;
            } else {
                // next step: generate and play
                playback.current_step = lfsr_next_and_step(&playback.temp_state);
                show_step(playback.current_step);
                buzzer_play(compute_tone_for_step(playback.current_step), playback.active_ms);
                playback.phase_start_ms = now;
                playback.substate = 1;
            }
        }
    }
}

/* map UART char to simon button */
static int simon_button_from_uart(char c) {
    switch (c) {
        case '1': case 'q': return 0;
        case '2': case 'w': return 1;
        case '3': case 'e': return 2;
        case '4': case 'r': return 3;
        default: return -1;
    }
}

/* SEED collection (non-blocking) */
typedef struct {
    uint8_t active;
    char buf[8];
    uint8_t got;
    uint32_t start_ms;
} seed_ctx_t;
static seed_ctx_t seed_ctx = {0};

/* Name entry context */
typedef struct {
    uint8_t active;
    char buf[MAX_NAME_LEN+1];
    uint8_t len;
    uint32_t last_input_ms;
} name_ctx_t;
static name_ctx_t name_ctx = {0};

/* High score storage */
static char highscore_names[MAX_SCORES][MAX_NAME_LEN+1];
static uint16_t highscores[MAX_SCORES];
static uint8_t num_scores = 0;

static void add_highscore(const char* name, uint16_t score) {
    uint8_t pos = num_scores;
    for (uint8_t i = 0; i < num_scores; ++i) {
        if (score > highscores[i]) { pos = i; break; }
    }
    if (pos >= MAX_SCORES && num_scores >= MAX_SCORES) return;
    if (num_scores < MAX_SCORES) num_scores++;
    for (int i = num_scores - 1; i > (int)pos; --i) {
        highscores[i] = highscores[i-1];
        memcpy(highscore_names[i], highscore_names[i-1], MAX_NAME_LEN+1);
    }
    highscores[pos] = score;
    strncpy(highscore_names[pos], name, MAX_NAME_LEN);
    highscore_names[pos][MAX_NAME_LEN] = '\0';
}

/* poll UART immediate keys non-blocking and handle them */
static void handle_uart_immediate(void) {
    int c;
    while ((c = uart_receive_char_nb()) >= 0) {
        if (c == ',' || c == 'k') { octave_shift++; if (octave_shift > 6) octave_shift = 6; }
        else if (c == '.' || c == 'l') { octave_shift--; if (octave_shift < -6) octave_shift = -6; }
        else if (c == '0' || c == 'p') {
            // RESET
            octave_shift = 0;
            stream_state = STUDENT_NUMBER_HEX;
            sequence_length = 1;
            game_start_state = stream_state;
            state = STATE_IDLE;
        } else if (c == '9' || c == 'o') {
            // start seed collection
            seed_ctx.active = 1;
            seed_ctx.got = 0;
            seed_ctx.start_ms = timer_get_ms();
        } else {
            // If other keys correspond to simon buttons while waiting to start, start a game
            int mapped = simon_button_from_uart((char)c);
            if (mapped >= 0 && state == STATE_IDLE) {
                update_pot_if_needed();
                playback.active_ms = last_pot_ms / 2;
                playback.off_ms = last_pot_ms - playback.active_ms;
                playback_start();
                state = STATE_PLAYBACK;
            }
        }
    }
}

/* collect seed characters non-blocking; apply pending seed only if all 8 lowercase hex digits */
static void seed_tick(void) {
    if (!seed_ctx.active) return;
    uint32_t now = timer_get_ms();
    int ch = uart_receive_char_nb();
    if (ch >= 0 && seed_ctx.got < 8) {
        seed_ctx.buf[seed_ctx.got++] = (char)ch;
    }
    if (seed_ctx.got >= 8 || (now - seed_ctx.start_ms) >= 2000) {
        if (seed_ctx.got >= 8) {
            uint32_t parsed = 0; int ok = 1;
            for (int i = 0; i < 8; ++i) {
                char cc = seed_ctx.buf[i];
                if (cc >= '0' && cc <= '9') parsed = (parsed<<4) | (cc - '0');
                else if (cc >= 'a' && cc <= 'f') parsed = (parsed<<4) | (10 + cc - 'a');
                else { ok = 0; break; }
            }
            if (ok) { pending_seed = parsed; pending_seed_set = 1; }
        }
        seed_ctx.active = 0;
        seed_ctx.got = 0;
    }
}

/* name entry tick non-blocking */
static void name_tick(void) {
    if (!name_ctx.active) return;
    int ch = uart_receive_char_nb();
    uint32_t now = timer_get_ms();
    if (ch >= 0) {
        char cc = (char)ch;
        if (cc == '\r') { /* ignore */ }
        else if (cc == '\n') {
            name_ctx.active = 0;
            name_ctx.buf[name_ctx.len] = '\0';
            add_highscore(name_ctx.buf, sequence_length);
            for (uint8_t i = 0; i < num_scores; ++i) {
                uart_send_string(highscore_names[i]);
                uart_send_char(' ');
                char buf[16];
                sprintf(buf, "%u\n", (unsigned)highscores[i]);
                uart_send_string(buf);
            }
            game_start_state = stream_state;
            sequence_length = 1;
            state = STATE_IDLE;
            return;
        } else {
            if (name_ctx.len < MAX_NAME_LEN) {
                name_ctx.buf[name_ctx.len++] = cc;
                name_ctx.last_input_ms = now;
            }
        }
    } else {
        if ((now - name_ctx.last_input_ms) >= 5000) {
            name_ctx.active = 0;
            name_ctx.buf[name_ctx.len] = '\0';
            add_highscore(name_ctx.buf, sequence_length);
            for (uint8_t i = 0; i < num_scores; ++i) {
                uart_send_string(highscore_names[i]);
                uart_send_char(' ');
                char buf[16];
                sprintf(buf, "%u\n", (unsigned)highscores[i]);
                uart_send_string(buf);
            }
            game_start_state = stream_state;
            sequence_length = 1;
            state = STATE_IDLE;
            return;
        }
    }
}

/* main state machine tick: non-blocking, called in main loop frequently */
static void game_tick(void) {
    // sample inputs and ADC
    buttons_sample();
    update_pot_if_needed();
    handle_uart_immediate();
    seed_tick();
    name_tick();

    // playback ticking if active
    if (state == STATE_PLAYBACK) {
        playback_tick();
    }

    // state-specific handling
    if (state == STATE_IDLE) {
        // apply pending seed when entering idle/new game
        if (pending_seed_set) {
            stream_state = pending_seed;
            pending_seed_set = 0;
        }
        game_start_state = stream_state;
        // detect button press to start
        for (int i = 0; i < 4; ++i) {
            if (buttons[i].pressed_event) {
                buttons[i].pressed_event = 0;
                update_pot_if_needed();
                playback.active_ms = last_pot_ms / 2;
                playback.off_ms = last_pot_ms - playback.active_ms;
                playback_start();
                state = STATE_PLAYBACK;
                break;
            }
        }
    } else if (state == STATE_USER_INPUT) {
        static uint32_t user_temp_state;
        static uint8_t user_state_init = 0;
        if (!user_state_init) {
            user_temp_state = game_start_state;
            for (uint16_t i = 0; i < user_index; ++i) lfsr_next_and_step(&user_temp_state);
            user_state_init = 1;
        }
        // check for button press events
        for (int i = 0; i < 4; ++i) {
            if (buttons[i].pressed_event) {
                buttons[i].pressed_event = 0;
                uint8_t expected = lfsr_next_and_step(&user_temp_state);
                uint16_t active_min = last_pot_ms / 2;
                show_step(i);
                buzzer_play(compute_tone_for_step(i), active_min);
                if ((uint8_t)i != expected) {
                    // fail
                    state = STATE_FAIL;
                    display_set(DIGIT1_PATTERN_G, DIGIT2_PATTERN_G);
                    buzzer_play(220, 1000);
                    user_state_init = 0;
                    break;
                } else {
                    user_index++;
                    if (user_index >= sequence_length) {
                        state = STATE_SUCCESS;
                        user_state_init = 0;
                        break;
                    }
                }
            }
        }
        // check UART mapped keys
        int ch;
        while ((ch = uart_receive_char_nb()) >= 0) {
            int mapped = simon_button_from_uart((char)ch);
            if (mapped >= 0) {
                uint8_t expected = lfsr_next_and_step(&user_temp_state);
                uint16_t active_min = last_pot_ms / 2;
                show_step(mapped);
                buzzer_play(compute_tone_for_step(mapped), active_min);
                if ((uint8_t)mapped != expected) {
                    state = STATE_FAIL;
                    display_set(DIGIT1_PATTERN_G, DIGIT2_PATTERN_G);
                    buzzer_play(220, 1000);
                    user_state_init = 0;
                    break;
                } else {
                    user_index++;
                    if (user_index >= sequence_length) {
                        state = STATE_SUCCESS;
                        user_state_init = 0;
                        break;
                    }
                }
            }
        }
    } else if (state == STATE_SUCCESS) {
        display_set(DIGIT1_PATTERN_8, DIGIT2_PATTERN_8);
        uart_send_string("SUCCESS\n");
        {
            char buf[16];
            sprintf(buf, "%u\n", (unsigned)sequence_length);
            uart_send_string(buf);
        }
        buzzer_play(800, 250);
        // append next step to stream_state
        lfsr_next_and_step(&stream_state);
        sequence_length++;
        update_pot_if_needed();
        playback.active_ms = last_pot_ms / 2;
        playback.off_ms = last_pot_ms - playback.active_ms;
        playback_start();
        state = STATE_PLAYBACK;
    } else if (state == STATE_FAIL) {
        // check high score eligibility
        if (num_scores < MAX_SCORES || sequence_length > highscores[num_scores - 1]) {
            uart_send_string("Enter name: ");
            name_ctx.active = 1;
            name_ctx.len = 0;
            name_ctx.last_input_ms = timer_get_ms();
            state = STATE_ENTER_NAME;
        } else {
            game_start_state = stream_state;
            sequence_length = 1;
            state = STATE_IDLE;
        }
    } else if (state == STATE_ENTER_NAME) {
        // processed by name_tick()
    }
}

/* main */
int main(void) {
    cli();
    initialisation();
    buttons_init();
    adc_init();
    uart_init();
    button_init();
    spi_init();
    pwm_init();
    timer_init();
    stream_state = STUDENT_NUMBER_HEX;
    game_start_state = stream_state;
    state = STATE_IDLE;
    sei();

    while (1) {
        game_tick();
    }
    return 0;
}