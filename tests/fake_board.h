/* A board made of memory. A test sets its state, runs the core and reads what it did. */
#ifndef PULSAR_FAKE_BOARD_H
#define PULSAR_FAKE_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "../core/pulsar.h"

#define FAKE_MAX_SENDS 8192
#define FAKE_MAX_LOG_LINES 256
#define FAKE_LOG_LINE_SIZE 160
#define FAKE_STORED_TEXT_SIZE 128

typedef struct {
    int destination;
    int64_t clock_ms; /* the clock when the send started */
    char pulse_time[PULSAR_TIME_SIZE];
} fake_send;

typedef struct {
    /* State a test sets. */
    int64_t clock_ms;
    int64_t end_ms; /* the clock fails from here on, which ends pulsar_run */
    bool is_clock_set;
    bool is_generator_failing;
    bool is_storage_failing;
    int failing_destination; /* sends to it cannot start, -1 for none */
    int http_status;         /* the answer every destination gives */
    uint8_t next_random_byte;
    void (*on_wait)(void); /* called each time the core waits, after the clock has moved */

    /* What the core did. */
    char stored_device_key[FAKE_STORED_TEXT_SIZE];
    bool has_stored_device_key;
    fake_send sends[FAKE_MAX_SENDS];
    int send_count;
    char last_pulse[PULSAR_PULSE_SIZE];
    char log_lines[FAKE_MAX_LOG_LINES][FAKE_LOG_LINE_SIZE];
    int log_line_count;
} fake_board;

extern fake_board fake;

void fake_board_reset(void);
int fake_board_count_log_lines(const char *text);

#endif
