#include <stdio.h>
#include <time.h>

#include <sodium.h>

#include "pulsar.h"

void pulsar_format_time(int64_t unix_seconds, char time_text[PULSAR_TIME_SIZE]) {
    time_t seconds = (time_t)unix_seconds;
    struct tm utc;

    gmtime_r(&seconds, &utc);
    strftime(time_text, PULSAR_TIME_SIZE, "%Y-%m-%dT%H:%M:%SZ", &utc);
}

/* The five values in a fixed order, one per line, with no line feed at the end. */
int pulsar_signed_message(char *message, size_t message_size, const char *public_key_hex,
                          const char *time_text, int interval_seconds, const char *number_hex) {
    int length = snprintf(message, message_size, "%d\n%s\n%s\n%d\n%s", PULSAR_PULSE_FORMAT_VERSION,
                          public_key_hex, time_text, interval_seconds, number_hex);

    return length < 0 || (size_t)length >= message_size ? -1 : length;
}

int pulsar_build_pulse(const pulsar_device_key *key, int64_t unix_seconds, int interval_seconds,
                       const uint8_t *number, size_t number_bytes, char *pulse, size_t pulse_size) {
    if (number_bytes < 1 || number_bytes > PULSAR_MAX_NUMBER_BYTES) {
        return -1;
    }
    if (interval_seconds < 1 || interval_seconds > PULSAR_MAX_INTERVAL_SECONDS) {
        return -1;
    }

    char public_key_hex[PULSAR_HEX_SIZE(PULSAR_PUBLIC_KEY_BYTES)];
    char number_hex[PULSAR_HEX_SIZE(PULSAR_MAX_NUMBER_BYTES)];
    char time_text[PULSAR_TIME_SIZE];
    pulsar_hex_encode(key->public_key, PULSAR_PUBLIC_KEY_BYTES, public_key_hex);
    pulsar_hex_encode(number, number_bytes, number_hex);
    pulsar_format_time(unix_seconds, time_text);

    char message[PULSAR_SIGNED_MESSAGE_SIZE];
    int message_length = pulsar_signed_message(message, sizeof(message), public_key_hex, time_text,
                                               interval_seconds, number_hex);
    if (message_length < 0) {
        return -1;
    }

    uint8_t signature[PULSAR_SIGNATURE_BYTES];
    if (crypto_sign_detached(signature, NULL, (const unsigned char *)message,
                             (unsigned long long)message_length, key->secret_key) != 0) {
        return -1;
    }
    char signature_hex[PULSAR_HEX_SIZE(PULSAR_SIGNATURE_BYTES)];
    pulsar_hex_encode(signature, PULSAR_SIGNATURE_BYTES, signature_hex);

    int pulse_length =
        snprintf(pulse, pulse_size,
                 "{\"version\":%d,\"public_key\":\"%s\",\"time\":\"%s\","
                 "\"interval_seconds\":%d,\"random_number\":\"%s\",\"signature\":\"%s\"}",
                 PULSAR_PULSE_FORMAT_VERSION, public_key_hex, time_text, interval_seconds,
                 number_hex, signature_hex);

    return pulse_length < 0 || (size_t)pulse_length >= pulse_size ? -1 : pulse_length;
}
