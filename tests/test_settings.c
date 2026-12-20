#include <string.h>

#include "../core/pulsar.h"
#include "check.h"
#include "fake_board.h"

static void test_accepted(void) {
    pulsar_settings settings;
    char error[PULSAR_ERROR_SIZE];

    CHECK(pulsar_settings_parse("url=http://localhost:8787/\r\n  number_bits = 256  \n"
                                "# a comment\n\ninterval_seconds = 5\n",
                                &settings, error) == 0);
    CHECK(settings.url_count == 1 && strcmp(settings.urls[0], "http://localhost:8787/") == 0);
    CHECK(settings.number_bits == 256 && settings.interval_seconds == 5);

    CHECK(pulsar_settings_parse("url = https://a.example/\nurl = https://b.example/\n"
                                "url = https://c.example/\n",
                                &settings, error) == 0);
    CHECK(settings.url_count == 3 && strcmp(settings.urls[2], "https://c.example/") == 0);
    CHECK(settings.number_bits == pulsar_active_profile.default_number_bits);
    CHECK(settings.interval_seconds == pulsar_active_profile.default_interval_seconds);

    CHECK(pulsar_settings_parse("url = https://a.example/\nnumber_bits = 8\n"
                                "interval_seconds = 86400",
                                &settings, error) == 0);
    CHECK(settings.number_bits == PULSAR_MIN_NUMBER_BITS);
    CHECK(settings.interval_seconds == PULSAR_MAX_INTERVAL_SECONDS);
}

static void test_refused(void) {
    pulsar_settings settings;
    char error[PULSAR_ERROR_SIZE];
    const char *refused[] = {
        "url = http://\n",
        "url = ftp://example.com/\n",
        "url = https://a.example/ b\n",
        "url = https://a.example/\nnumber_bits = 12\n",
        "url = https://a.example/\nnumber_bits = 0\n",
        "url = https://a.example/\nnumber_bits = 4104\n",
        "url = https://a.example/\nnumber_bits = -8\n",
        "url = https://a.example/\ninterval_seconds = 0\n",
        "url = https://a.example/\ninterval_seconds = 1s\n",
        "url = https://a.example/\ninterval_seconds = 86401\n",
        "url = https://a.example/\ninterval_seconds = 99999999999999999999\n",
        "url = https://a.example/\ncolour = blue\n",
        "url = https://a.example/\nnumber_bits\n",
    };

    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        error[0] = '\0';
        CHECK(pulsar_settings_parse(refused[i], &settings, error) != 0);
        CHECK(error[0] != '\0');
    }
    CHECK(pulsar_settings_parse("url = https://a.example/\nurl = https://b.example/\n"
                                "url = https://c.example/\nurl = https://d.example/\n",
                                &settings, error) != 0);
}

static void test_default_url(void) {
    pulsar_settings settings;
    char error[PULSAR_ERROR_SIZE];
    const char *default_url = pulsar_active_profile.default_url;

    if (default_url == NULL) {
        CHECK(pulsar_settings_parse("", &settings, error) != 0);
        return;
    }
    CHECK(pulsar_settings_parse("interval_seconds = 60\n", &settings, error) == 0);
    CHECK(settings.url_count == 1 && strcmp(settings.urls[0], default_url) == 0);
    CHECK(settings.interval_seconds == 60);

    CHECK(pulsar_settings_parse("url = https://a.example/\n", &settings, error) == 0);
    CHECK(settings.url_count == 1 && strcmp(settings.urls[0], "https://a.example/") == 0);
}

static void test_unreadable_settings_stop(void) {
    pulsar_settings settings;
    char error[PULSAR_ERROR_SIZE];

    fake_board_reset();
    fake.is_storage_failing = true;
    CHECK(pulsar_settings_load(&settings, error) != 0);
}

void test_settings(void) {
    test_accepted();
    test_refused();
    test_default_url();
    test_unreadable_settings_stop();
}
