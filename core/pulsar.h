/* Pulsar core: plain C, the same on every board. */
#ifndef PULSAR_H
#define PULSAR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PULSAR_FIRMWARE_VERSION "0.1.0"
#define PULSAR_PULSE_FORMAT_VERSION 1

#define PULSAR_PUBLIC_KEY_BYTES 32
#define PULSAR_SEED_BYTES 32
#define PULSAR_SECRET_KEY_BYTES 64
#define PULSAR_SIGNATURE_BYTES 64

#define PULSAR_MIN_NUMBER_BITS 8
#define PULSAR_MAX_NUMBER_BITS 4096
#define PULSAR_MAX_NUMBER_BYTES (PULSAR_MAX_NUMBER_BITS / 8)
#define PULSAR_MAX_INTERVAL_SECONDS 86400

#define PULSAR_MAX_DESTINATIONS 3
#define PULSAR_MAX_URL_LENGTH 255

/* Buffer sizes, ending zero included. */
#define PULSAR_HEX_SIZE(byte_count) ((byte_count) * 2 + 1)
#define PULSAR_TIME_SIZE sizeof("YYYY-MM-DDTHH:MM:SSZ")
#define PULSAR_SIGNED_MESSAGE_SIZE 1280
#define PULSAR_PULSE_SIZE 1536
#define PULSAR_ERROR_SIZE 384

#define PULSAR_SEND_TIMEOUT_MS 4000

typedef struct {
    uint8_t public_key[PULSAR_PUBLIC_KEY_BYTES];
    uint8_t secret_key[PULSAR_SECRET_KEY_BYTES];
} pulsar_device_key;

typedef struct {
    char urls[PULSAR_MAX_DESTINATIONS][PULSAR_MAX_URL_LENGTH + 1];
    int url_count;
    int number_bits;
    int interval_seconds;
} pulsar_settings;

/* The defaults of a build. One profile is compiled into each build. */
typedef struct {
    const char *name;
    const char *default_url; /* NULL when there is none */
    int default_number_bits;
    int default_interval_seconds;
} pulsar_profile;

extern const pulsar_profile pulsar_active_profile;

typedef struct {
    bool log_every_send;
    int64_t pulse_limit; /* 0 runs forever */
} pulsar_run_options;

/* Functions return 0 on success and -1 on failure, unless they return a length. */

void pulsar_hex_encode(const uint8_t *bytes, size_t byte_count, char *hex);
int pulsar_hex_decode(const char *hex, uint8_t *bytes, size_t byte_count);

void pulsar_format_time(int64_t unix_seconds, char time_text[PULSAR_TIME_SIZE]);

/* Writes the exact text a Pulsar signs. Returns its length. */
int pulsar_signed_message(char *message, size_t message_size, const char *public_key_hex,
                          const char *time_text, int interval_seconds, const char *number_hex);

/* Writes a complete pulse as JSON. Returns its length. */
int pulsar_build_pulse(const pulsar_device_key *key, int64_t unix_seconds, int interval_seconds,
                       const uint8_t *number, size_t number_bytes, char *pulse, size_t pulse_size);

int pulsar_device_key_from_seed(pulsar_device_key *key, const uint8_t seed[PULSAR_SEED_BYTES]);
int pulsar_device_key_load_or_create(pulsar_device_key *key, bool *was_created);

int pulsar_settings_parse(const char *text, pulsar_settings *settings,
                          char error[PULSAR_ERROR_SIZE]);
int pulsar_settings_load(pulsar_settings *settings, char error[PULSAR_ERROR_SIZE]);

/* Draws one number from the board and writes its pulse. Returns the pulse length. */
int pulsar_draw_pulse(const pulsar_device_key *key, const pulsar_settings *settings,
                      int64_t unix_seconds, char *pulse, size_t pulse_size);

int pulsar_run(const pulsar_device_key *key, const pulsar_settings *settings,
               const pulsar_run_options *options);

/* Called by the board when a send ends. http_status is 0 when no response came. */
void pulsar_report_send_result(int destination, const char *pulse_time, int http_status,
                               const char *detail);

#endif
