#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../core/board.h"
#include "fake_board.h"

#define HTTP_NO_CONTENT 204

fake_board fake;

void fake_board_reset(void) {
    memset(&fake, 0, sizeof(fake));
    fake.is_clock_set = true;
    fake.failing_destination = -1;
    fake.http_status = HTTP_NO_CONTENT;
}

int fake_board_count_log_lines(const char *text) {
    int count = 0;

    for (int i = 0; i < fake.log_line_count; i++) {
        if (strstr(fake.log_lines[i], text) != NULL) {
            count++;
        }
    }
    return count;
}

int board_random(uint8_t *bytes, size_t byte_count) {
    if (fake.is_generator_failing) {
        return -1;
    }
    for (size_t i = 0; i < byte_count; i++) {
        bytes[i] = fake.next_random_byte++;
    }
    return 0;
}

int board_clock(int64_t *unix_ms, bool *is_set) {
    if (fake.end_ms != 0 && fake.clock_ms >= fake.end_ms) {
        return -1;
    }
    *unix_ms = fake.clock_ms;
    *is_set = fake.is_clock_set;
    return 0;
}

void board_wait_until(int64_t unix_ms) {
    if (unix_ms > fake.clock_ms) {
        fake.clock_ms = unix_ms;
    }
    if (fake.on_wait != NULL) {
        fake.on_wait();
    }
}

int board_send(int destination, const char *url, const char *pulse_time, const char *body,
               size_t body_length, int timeout_ms) {
    (void)url;
    (void)body_length;
    (void)timeout_ms;

    if (destination == fake.failing_destination || fake.send_count == FAKE_MAX_SENDS) {
        return -1;
    }
    fake_send *send = &fake.sends[fake.send_count++];
    send->destination = destination;
    send->clock_ms = fake.clock_ms;
    snprintf(send->pulse_time, sizeof(send->pulse_time), "%s", pulse_time);
    snprintf(fake.last_pulse, sizeof(fake.last_pulse), "%s", body);

    pulsar_report_send_result(destination, pulse_time, fake.http_status, "");
    return 0;
}

int board_storage_read(const char *name, char *text, size_t text_size, bool *is_stored) {
    *is_stored = strcmp(name, BOARD_DEVICE_KEY_NAME) == 0 && fake.has_stored_device_key;
    text[0] = '\0';
    if (fake.is_storage_failing) {
        return -1;
    }
    if (*is_stored) {
        snprintf(text, text_size, "%s", fake.stored_device_key);
    }
    return 0;
}

int board_storage_write(const char *name, const char *text, bool is_secret) {
    if (strcmp(name, BOARD_DEVICE_KEY_NAME) != 0 || !is_secret || fake.is_storage_failing) {
        return -1;
    }
    snprintf(fake.stored_device_key, sizeof(fake.stored_device_key), "%s", text);
    fake.has_stored_device_key = true;
    return 0;
}

void board_log(const char *format, ...) {
    va_list arguments;

    if (fake.log_line_count == FAKE_MAX_LOG_LINES) {
        return;
    }
    va_start(arguments, format);
    vsnprintf(fake.log_lines[fake.log_line_count], FAKE_LOG_LINE_SIZE, format, arguments);
    va_end(arguments);
    fake.log_line_count++;
}
