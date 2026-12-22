/* What every board provides to the core. Functions return 0 on success and -1 on failure. */
#ifndef PULSAR_BOARD_H
#define PULSAR_BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOARD_DEVICE_KEY_NAME "device.key"
#define BOARD_SETTINGS_NAME "pulsar.conf"

/* Fills bytes from the hardware random generator only. */
int board_random(uint8_t *bytes, size_t byte_count);

/* is_set is false while the clock is not synchronized with the network. */
int board_clock(int64_t *unix_ms, bool *is_set);

/* Waits until the clock reaches unix_ms. Sends in flight progress during the wait. */
void board_wait_until(int64_t unix_ms);

/* Starts one HTTP POST and returns. The result goes to pulsar_report_send_result. */
int board_send(int destination, const char *url, const char *pulse_time, const char *body,
               size_t body_length, int timeout_ms);

/* is_stored is false when there is no such text. A text that cannot be read is a failure. */
int board_storage_read(const char *name, char *text, size_t text_size, bool *is_stored);

/* A secret text is readable by the Pulsar only. */
int board_storage_write(const char *name, const char *text, bool is_secret);

void board_log(const char *format, ...);

#endif
