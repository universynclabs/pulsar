/*
 * Device settings are a text with one "name = value" per line.
 * "url" may appear up to PULSAR_MAX_DESTINATIONS times. Lines starting with # are comments.
 * A setting that is not in the text takes the default of the profile.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "pulsar.h"

#define MAX_LINE_LENGTH 511
#define SETTINGS_TEXT_SIZE 2048

/* Above every setting, and far below the largest int. */
#define MAX_WHOLE_NUMBER 1000000

/* Writes the message, followed by the refused value when there is one. */
static int fail(char error[PULSAR_ERROR_SIZE], const char *message, const char *value) {
    if (value == NULL) {
        snprintf(error, PULSAR_ERROR_SIZE, "%s", message);
    } else {
        snprintf(error, PULSAR_ERROR_SIZE, "%s: \"%s\"", message, value);
    }
    return -1;
}

static char *trim(char *text) {
    while (*text == ' ' || *text == '\t') {
        text++;
    }
    char *end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
        end--;
    }
    *end = '\0';
    return text;
}

static int parse_whole_number(const char *text, int *number) {
    char *end;
    long value = strtol(text, &end, 10);

    if (end == text || *end != '\0' || value < 0 || value > MAX_WHOLE_NUMBER) {
        return -1;
    }
    *number = (int)value;
    return 0;
}

static bool is_http_url(const char *url) {
    const char *host = NULL;

    if (strncmp(url, "https://", 8) == 0) {
        host = url + 8;
    } else if (strncmp(url, "http://", 7) == 0) {
        host = url + 7;
    }
    if (host == NULL || *host == '\0' || *host == '/' || strlen(url) > PULSAR_MAX_URL_LENGTH) {
        return false;
    }
    for (const char *c = url; *c != '\0'; c++) {
        if (*c <= ' ' || *c == '"' || *c == '\\' || *c == 127) {
            return false;
        }
    }
    return true;
}

static int add_url(pulsar_settings *settings, const char *value, char error[PULSAR_ERROR_SIZE]) {
    if (!is_http_url(value)) {
        return fail(error, "Not a web address starting with https:// or http://", value);
    }
    if (settings->url_count == PULSAR_MAX_DESTINATIONS) {
        return fail(error, "Too many web addresses", NULL);
    }
    snprintf(settings->urls[settings->url_count], sizeof(settings->urls[0]), "%s", value);
    settings->url_count++;
    return 0;
}

static int set_number_bits(pulsar_settings *settings, const char *value,
                           char error[PULSAR_ERROR_SIZE]) {
    int number_bits;

    if (parse_whole_number(value, &number_bits) != 0 || number_bits < PULSAR_MIN_NUMBER_BITS ||
        number_bits > PULSAR_MAX_NUMBER_BITS || number_bits % 8 != 0) {
        return fail(error, "number_bits must be a multiple of 8, from 8 to 4096", value);
    }
    settings->number_bits = number_bits;
    return 0;
}

static int set_interval_seconds(pulsar_settings *settings, const char *value,
                                char error[PULSAR_ERROR_SIZE]) {
    int interval_seconds;

    if (parse_whole_number(value, &interval_seconds) != 0 || interval_seconds < 1 ||
        interval_seconds > PULSAR_MAX_INTERVAL_SECONDS) {
        return fail(error, "interval_seconds must be from 1 to 86400", value);
    }
    settings->interval_seconds = interval_seconds;
    return 0;
}

static int apply_line(pulsar_settings *settings, char *line, char error[PULSAR_ERROR_SIZE]) {
    char *name = trim(line);
    if (*name == '\0' || *name == '#') {
        return 0;
    }

    char *separator = strchr(name, '=');
    if (separator == NULL) {
        return fail(error, "Not written as name = value", name);
    }
    *separator = '\0';
    name = trim(name);
    const char *value = trim(separator + 1);

    if (strcmp(name, "url") == 0) {
        return add_url(settings, value, error);
    }
    if (strcmp(name, "number_bits") == 0) {
        return set_number_bits(settings, value, error);
    }
    if (strcmp(name, "interval_seconds") == 0) {
        return set_interval_seconds(settings, value, error);
    }
    return fail(error, "Not a setting", name);
}

static int apply_default_url(pulsar_settings *settings, char error[PULSAR_ERROR_SIZE]) {
    if (settings->url_count > 0) {
        return 0;
    }
    if (pulsar_active_profile.default_url == NULL) {
        return fail(error, "No web address. Add a line such as: url = https://example.com/pulse",
                    NULL);
    }
    return add_url(settings, pulsar_active_profile.default_url, error);
}

int pulsar_settings_parse(const char *text, pulsar_settings *settings,
                          char error[PULSAR_ERROR_SIZE]) {
    char line[MAX_LINE_LENGTH + 1];

    memset(settings, 0, sizeof(*settings));
    settings->number_bits = pulsar_active_profile.default_number_bits;
    settings->interval_seconds = pulsar_active_profile.default_interval_seconds;

    while (*text != '\0') {
        size_t line_length = strcspn(text, "\n");
        if (line_length > MAX_LINE_LENGTH) {
            return fail(error, "A line is too long", NULL);
        }
        memcpy(line, text, line_length);
        line[line_length] = '\0';
        text += line_length;
        if (*text == '\n') {
            text++;
        }

        if (apply_line(settings, line, error) != 0) {
            return -1;
        }
    }
    return apply_default_url(settings, error);
}

int pulsar_settings_load(pulsar_settings *settings, char error[PULSAR_ERROR_SIZE]) {
    char text[SETTINGS_TEXT_SIZE];
    bool is_stored;

    if (board_storage_read(BOARD_SETTINGS_NAME, text, sizeof(text), &is_stored) != 0) {
        return fail(error, "The settings are stored but cannot be read", NULL);
    }
    return pulsar_settings_parse(text, settings, error);
}
