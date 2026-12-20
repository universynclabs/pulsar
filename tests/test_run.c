/* Tests of the run loop: which pulses go out, and when, as the board changes under it. */
#include <stdlib.h>
#include <string.h>

#include <sodium.h>

#include "../core/pulsar.h"
#include "check.h"
#include "fake_board.h"

#define START_SECONDS 946684800 /* 2000-01-01T00:00:00Z */
#define START_MS (START_SECONDS * 1000LL + 500)
#define SECONDS_PER_HOUR 3600

static pulsar_device_key key;
static pulsar_settings settings;

static int64_t seconds_since_start(void) {
    return fake.clock_ms / 1000 - START_SECONDS;
}

static void start_board(const char *settings_text) {
    char error[PULSAR_ERROR_SIZE];
    bool was_created;

    fake_board_reset();
    fake.clock_ms = START_MS;
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) == 0);
    CHECK(pulsar_settings_parse(settings_text, &settings, error) == 0);
}

static void run_pulses(int64_t pulse_limit) {
    pulsar_run_options options = {.log_every_send = false, .pulse_limit = pulse_limit};

    CHECK(pulsar_run(&key, &settings, &options) == 0);
}

/* Runs until the clock of the board reaches the given second, where the board ends the run. */
static void run_for_seconds(int64_t seconds) {
    pulsar_run_options options = {.log_every_send = false, .pulse_limit = 0};

    fake.end_ms = (START_SECONDS + seconds) * 1000LL;
    CHECK(pulsar_run(&key, &settings, &options) == -1);
}

static bool are_send_times_increasing(void) {
    for (int i = 1; i < fake.send_count; i++) {
        if (strcmp(fake.sends[i - 1].pulse_time, fake.sends[i].pulse_time) >= 0) {
            return false;
        }
    }
    return true;
}

static int count_sends_between(int64_t first_second, int64_t last_second) {
    int count = 0;

    for (int i = 0; i < fake.send_count; i++) {
        int64_t second = fake.sends[i].clock_ms / 1000 - START_SECONDS;
        if (second >= first_second && second <= last_second) {
            count++;
        }
    }
    return count;
}

static void test_one_pulse_per_second(void) {
    char expected_time[PULSAR_TIME_SIZE];

    start_board("url = https://a.example/\n");
    run_pulses(5);

    CHECK(fake.send_count == 5);
    for (int i = 0; i < fake.send_count; i++) {
        pulsar_format_time(START_SECONDS + 1 + i, expected_time);
        CHECK(strcmp(fake.sends[i].pulse_time, expected_time) == 0);
        CHECK(fake.sends[i].clock_ms % 1000 == 0);
    }
}

static void test_pulses_on_interval_boundaries(void) {
    start_board("url = https://a.example/\ninterval_seconds = 60\n");
    run_pulses(3);

    CHECK(fake.send_count == 3);
    for (int i = 0; i < fake.send_count; i++) {
        CHECK(fake.sends[i].clock_ms == (START_SECONDS + 60LL * (i + 1)) * 1000);
    }
    CHECK(strstr(fake.last_pulse, "\"interval_seconds\":60,") != NULL);
}

static void set_clock_after_five_seconds(void) {
    fake.is_clock_set = seconds_since_start() >= 5;
}

static void test_nothing_before_the_clock_is_set(void) {
    start_board("url = https://a.example/\n");
    fake.is_clock_set = false;
    fake.on_wait = set_clock_after_five_seconds;
    run_for_seconds(9);

    CHECK(count_sends_between(0, 5) == 0);
    CHECK(count_sends_between(6, 8) == 3);
    CHECK(fake_board_count_log_lines("Waiting for the network to set the clock") == 1);
    CHECK(fake_board_count_log_lines("The clock is set") == 1);
}

static void lose_clock_from_three_to_six(void) {
    fake.is_clock_set = seconds_since_start() < 3 || seconds_since_start() > 6;
}

static void test_nothing_while_the_clock_is_lost(void) {
    start_board("url = https://a.example/\n");
    fake.on_wait = lose_clock_from_three_to_six;
    run_for_seconds(10);

    CHECK(count_sends_between(1, 2) == 2);
    CHECK(count_sends_between(3, 6) == 0);
    CHECK(count_sends_between(7, 9) > 0);
    CHECK(are_send_times_increasing());
}

static bool has_stepped_back;

static void step_clock_back_once(void) {
    if (!has_stepped_back && seconds_since_start() >= 3) {
        fake.clock_ms -= 2000;
        has_stepped_back = true;
    }
}

static void test_time_never_goes_back(void) {
    start_board("url = https://a.example/\n");
    has_stepped_back = false;
    fake.on_wait = step_clock_back_once;
    run_for_seconds(8);

    CHECK(has_stepped_back);
    CHECK(fake.send_count > 3);
    CHECK(are_send_times_increasing());
}

static void fail_generator_from_three_to_six(void) {
    fake.is_generator_failing = seconds_since_start() >= 3 && seconds_since_start() <= 6;
}

static void test_nothing_while_the_generator_fails(void) {
    start_board("url = https://a.example/\n");
    fake.on_wait = fail_generator_from_three_to_six;
    run_for_seconds(10);

    CHECK(count_sends_between(1, 2) == 2);
    CHECK(count_sends_between(3, 6) == 0);
    CHECK(count_sends_between(7, 9) == 3);
    CHECK(fake_board_count_log_lines("no pulse: the random generator failed") == 1);
    CHECK(fake_board_count_log_lines("the random generator works again") == 1);
}

static void test_every_destination_gets_every_pulse(void) {
    start_board("url = https://a.example/\nurl = https://b.example/\nurl = https://c.example/\n");
    run_pulses(2);

    CHECK(fake.send_count == 6);
    for (int i = 0; i < fake.send_count; i++) {
        CHECK(fake.sends[i].destination == i % 3);
        CHECK(strcmp(fake.sends[i].pulse_time, fake.sends[i - i % 3].pulse_time) == 0);
    }
}

static void test_a_failing_destination_stops_no_other(void) {
    start_board("url = https://a.example/\nurl = https://b.example/\nurl = https://c.example/\n");
    fake.failing_destination = 1;
    run_pulses(4);

    CHECK(fake.send_count == 8);
    for (int i = 0; i < fake.send_count; i++) {
        CHECK(fake.sends[i].destination != 1);
    }
    CHECK(fake_board_count_log_lines("address 2  lost: the send could not start") == 1);
}

static void refuse_from_five_to_eight(void) {
    fake.http_status = seconds_since_start() >= 5 && seconds_since_start() <= 8 ? 403 : 204;
}

static void test_only_changes_are_logged(void) {
    start_board("url = https://a.example/\n");
    fake.on_wait = refuse_from_five_to_eight;
    run_for_seconds(13);

    CHECK(fake.send_count == 12);
    CHECK(fake_board_count_log_lines("accepted (204)") == 2);
    CHECK(fake_board_count_log_lines("refused (403)") == 1);
}

static void test_totals_every_hour(void) {
    start_board("url = https://a.example/\n");
    run_for_seconds(2 * SECONDS_PER_HOUR + 100);

    CHECK(fake_board_count_log_lines("last hour: 3600 accepted, 0 refused, 0 lost") == 2);
}

/* Copies the value of a text field of a pulse. */
static int read_pulse_field(const char *pulse, const char *name, char *value, size_t value_size) {
    char label[48];
    snprintf(label, sizeof(label), "\"%s\":\"", name);

    const char *start = strstr(pulse, label);
    if (start == NULL) {
        return -1;
    }
    start += strlen(label);
    size_t length = strcspn(start, "\"");
    if (length >= value_size) {
        return -1;
    }
    memcpy(value, start, length);
    value[length] = '\0';
    return 0;
}

static bool is_pulse_signature_valid(const char *pulse, int interval_seconds) {
    char public_key_hex[PULSAR_HEX_SIZE(PULSAR_PUBLIC_KEY_BYTES)];
    char signature_hex[PULSAR_HEX_SIZE(PULSAR_SIGNATURE_BYTES)];
    char number_hex[PULSAR_HEX_SIZE(PULSAR_MAX_NUMBER_BYTES)];
    char time_text[PULSAR_TIME_SIZE];
    char message[PULSAR_SIGNED_MESSAGE_SIZE];
    uint8_t public_key[PULSAR_PUBLIC_KEY_BYTES];
    uint8_t signature[PULSAR_SIGNATURE_BYTES];

    if (read_pulse_field(pulse, "public_key", public_key_hex, sizeof(public_key_hex)) != 0 ||
        read_pulse_field(pulse, "signature", signature_hex, sizeof(signature_hex)) != 0 ||
        read_pulse_field(pulse, "random_number", number_hex, sizeof(number_hex)) != 0 ||
        read_pulse_field(pulse, "time", time_text, sizeof(time_text)) != 0 ||
        pulsar_hex_decode(public_key_hex, public_key, sizeof(public_key)) != 0 ||
        pulsar_hex_decode(signature_hex, signature, sizeof(signature)) != 0) {
        return false;
    }
    int length = pulsar_signed_message(message, sizeof(message), public_key_hex, time_text,
                                       interval_seconds, number_hex);
    return length > 0 && crypto_sign_verify_detached(signature, (const unsigned char *)message,
                                                     (unsigned long long)length, public_key) == 0;
}

static void test_a_sent_pulse_is_complete_and_signed(void) {
    char value[PULSAR_HEX_SIZE(PULSAR_MAX_NUMBER_BYTES)];
    char public_key_hex[PULSAR_HEX_SIZE(PULSAR_PUBLIC_KEY_BYTES)];
    char *number;

    start_board("url = https://a.example/\nnumber_bits = 256\n");
    fake.next_random_byte = 0x10;
    run_pulses(3);

    pulsar_hex_encode(key.public_key, PULSAR_PUBLIC_KEY_BYTES, public_key_hex);
    CHECK(strstr(fake.last_pulse, "{\"version\":1,") == fake.last_pulse);
    CHECK(read_pulse_field(fake.last_pulse, "public_key", value, sizeof(value)) == 0);
    CHECK(strcmp(value, public_key_hex) == 0);
    CHECK(read_pulse_field(fake.last_pulse, "time", value, sizeof(value)) == 0);
    CHECK(strcmp(value, fake.sends[2].pulse_time) == 0);

    /* The number is the bytes of the generator, in order, with nothing mixed in. */
    CHECK(read_pulse_field(fake.last_pulse, "random_number", value, sizeof(value)) == 0);
    CHECK(strlen(value) == 64 && strncmp(value, "505152535455", 12) == 0);

    CHECK(is_pulse_signature_valid(fake.last_pulse, 1));
    CHECK(!is_pulse_signature_valid(fake.last_pulse, 2));
    number = strstr(fake.last_pulse, "505152");
    CHECK(number != NULL);
    if (number != NULL) {
        number[0] = '6';
        CHECK(!is_pulse_signature_valid(fake.last_pulse, 1));
    }
}

void test_run(void) {
    test_one_pulse_per_second();
    test_pulses_on_interval_boundaries();
    test_nothing_before_the_clock_is_set();
    test_nothing_while_the_clock_is_lost();
    test_time_never_goes_back();
    test_nothing_while_the_generator_fails();
    test_every_destination_gets_every_pulse();
    test_a_failing_destination_stops_no_other();
    test_only_changes_are_logged();
    test_totals_every_hour();
    test_a_sent_pulse_is_complete_and_signed();
}
