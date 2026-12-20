#include <string.h>

#include "../core/pulsar.h"
#include "check.h"

#define KNOWN_UNIX_SECONDS 946684800 /* 2000-01-01T00:00:00Z */
#define KNOWN_TIME "2000-01-01T00:00:00Z"
#define KNOWN_NUMBER_BYTES 128

static void test_hex(void) {
    const uint8_t bytes[] = {0x00, 0x0f, 0xa3, 0xff};
    char hex[PULSAR_HEX_SIZE(sizeof(bytes))];
    uint8_t decoded[sizeof(bytes)];

    pulsar_hex_encode(bytes, sizeof(bytes), hex);
    CHECK(strcmp(hex, "000fa3ff") == 0);
    CHECK(pulsar_hex_decode(hex, decoded, sizeof(decoded)) == 0);
    CHECK(memcmp(bytes, decoded, sizeof(bytes)) == 0);

    CHECK(pulsar_hex_decode("000FA3FF", decoded, sizeof(decoded)) != 0);
    CHECK(pulsar_hex_decode("000fa3", decoded, sizeof(decoded)) != 0);
    CHECK(pulsar_hex_decode("000fa3ff00", decoded, sizeof(decoded)) != 0);
    CHECK(pulsar_hex_decode("000fa3fg", decoded, sizeof(decoded)) != 0);
}

static void test_time(void) {
    char time_text[PULSAR_TIME_SIZE];

    pulsar_format_time(0, time_text);
    CHECK(strcmp(time_text, "1970-01-01T00:00:00Z") == 0);
    pulsar_format_time(KNOWN_UNIX_SECONDS, time_text);
    CHECK(strcmp(time_text, KNOWN_TIME) == 0);
    pulsar_format_time(951868799, time_text);
    CHECK(strcmp(time_text, "2000-02-29T23:59:59Z") == 0);
    pulsar_format_time(951868800, time_text);
    CHECK(strcmp(time_text, "2000-03-01T00:00:00Z") == 0);
    pulsar_format_time(4102444799, time_text);
    CHECK(strcmp(time_text, "2099-12-31T23:59:59Z") == 0);
}

static void test_signed_message(void) {
    char message[PULSAR_SIGNED_MESSAGE_SIZE];
    char too_small[10];

    int length = pulsar_signed_message(message, sizeof(message), "aabb", KNOWN_TIME, 60, "0102");
    CHECK(length == 35);
    CHECK(strcmp(message, "1\naabb\n" KNOWN_TIME "\n60\n0102") == 0);
    CHECK(pulsar_signed_message(too_small, sizeof(too_small), "aabb", KNOWN_TIME, 60, "0102") ==
          -1);
}

/* The expected key and signature come from another Ed25519 program, the Web Crypto API. */
static void test_known_pulse(void) {
    uint8_t seed[PULSAR_SEED_BYTES];
    uint8_t number[KNOWN_NUMBER_BYTES];
    pulsar_device_key key;
    char pulse[PULSAR_PULSE_SIZE];

    for (size_t i = 0; i < sizeof(seed); i++) {
        seed[i] = (uint8_t)i;
    }
    for (size_t i = 0; i < sizeof(number); i++) {
        number[i] = (uint8_t)(i * 7 + 3);
    }
    CHECK(pulsar_device_key_from_seed(&key, seed) == 0);

    int length = pulsar_build_pulse(&key, KNOWN_UNIX_SECONDS, 1, number, sizeof(number), pulse,
                                    sizeof(pulse));
    CHECK(length > 0 && (size_t)length == strlen(pulse));
    CHECK(strstr(pulse, "{\"version\":1,\"public_key\":\"03a107bff3ce10be1d70dd18e74bc09967e4d630"
                        "9ba50d5f1ddc8664125531b8\",\"time\":\"" KNOWN_TIME "\","
                        "\"interval_seconds\":1,\"random_number\":\"030a11181f262d34") == pulse);
    CHECK(strstr(pulse,
                 "\"signature\":\"6eff8e73a170ba1e8300ec1c0f5f18ab9a91644f088f59022456f2525e"
                 "81a267e00a4b838a6dfc245883783e528d12145f66e01b30d09dd7669394c880f31404\"}") !=
          NULL);
}

static void test_pulse_limits(void) {
    const uint8_t largest_number[PULSAR_MAX_NUMBER_BYTES] = {0};
    const uint8_t seed[PULSAR_SEED_BYTES] = {0};
    pulsar_device_key key;
    char pulse[PULSAR_PULSE_SIZE];
    char too_small[100];

    CHECK(pulsar_device_key_from_seed(&key, seed) == 0);
    CHECK(pulsar_build_pulse(&key, 0, PULSAR_MAX_INTERVAL_SECONDS, largest_number,
                             sizeof(largest_number), pulse, sizeof(pulse)) > 0);

    CHECK(pulsar_build_pulse(&key, 0, 1, largest_number, 0, pulse, sizeof(pulse)) == -1);
    CHECK(pulsar_build_pulse(&key, 0, 0, largest_number, 16, pulse, sizeof(pulse)) == -1);
    CHECK(pulsar_build_pulse(&key, 0, PULSAR_MAX_INTERVAL_SECONDS + 1, largest_number, 16, pulse,
                             sizeof(pulse)) == -1);
    CHECK(pulsar_build_pulse(&key, 0, 1, largest_number, 16, too_small, sizeof(too_small)) == -1);
}

void test_pulse(void) {
    test_hex();
    test_time();
    test_signed_message();
    test_known_pulse();
    test_pulse_limits();
}
