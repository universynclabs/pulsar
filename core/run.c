#include <string.h>

#include "board.h"
#include "pulsar.h"

#define MS_PER_SECOND 1000
#define SECONDS_PER_HOUR 3600

typedef enum { SEND_NOT_YET, SEND_ACCEPTED, SEND_REFUSED, SEND_LOST } send_outcome;

typedef struct {
    send_outcome last_outcome;
    int last_http_status;
    long accepted_count;
    long refused_count;
    long lost_count;
} destination_log;

static destination_log destination_logs[PULSAR_MAX_DESTINATIONS];
static bool log_every_send;

static send_outcome outcome_of(int http_status) {
    if (http_status == 0) {
        return SEND_LOST;
    }
    if (http_status >= 200 && http_status < 300) {
        return SEND_ACCEPTED;
    }
    return SEND_REFUSED;
}

static void count_outcome(destination_log *log, send_outcome outcome) {
    if (outcome == SEND_ACCEPTED) {
        log->accepted_count++;
    } else if (outcome == SEND_REFUSED) {
        log->refused_count++;
    } else {
        log->lost_count++;
    }
}

static void log_outcome(int destination, const char *pulse_time, send_outcome outcome,
                        int http_status, const char *detail) {
    int address_number = destination + 1;

    if (outcome == SEND_ACCEPTED) {
        board_log("%s  address %d  accepted (%d)", pulse_time, address_number, http_status);
    } else if (outcome == SEND_REFUSED) {
        board_log("%s  address %d  refused (%d) %s", pulse_time, address_number, http_status,
                  detail);
    } else {
        board_log("%s  address %d  lost: %s", pulse_time, address_number, detail);
    }
}

/* Logs a destination only when its outcome changes: one line per send would be 86,400 a day. */
void pulsar_report_send_result(int destination, const char *pulse_time, int http_status,
                               const char *detail) {
    if (destination < 0 || destination >= PULSAR_MAX_DESTINATIONS) {
        return;
    }
    destination_log *log = &destination_logs[destination];
    send_outcome outcome = outcome_of(http_status);
    bool has_changed = outcome != log->last_outcome || http_status != log->last_http_status;

    count_outcome(log, outcome);
    log->last_outcome = outcome;
    log->last_http_status = http_status;
    if (has_changed || log_every_send) {
        log_outcome(destination, pulse_time, outcome, http_status, detail != NULL ? detail : "");
    }
}

static void log_and_reset_totals(const pulsar_settings *settings, const char *pulse_time) {
    for (int i = 0; i < settings->url_count; i++) {
        destination_log *log = &destination_logs[i];

        board_log("%s  address %d  last hour: %ld accepted, %ld refused, %ld lost", pulse_time,
                  i + 1, log->accepted_count, log->refused_count, log->lost_count);
        log->accepted_count = 0;
        log->refused_count = 0;
        log->lost_count = 0;
    }
}

int pulsar_draw_pulse(const pulsar_device_key *key, const pulsar_settings *settings,
                      int64_t unix_seconds, char *pulse, size_t pulse_size) {
    uint8_t number[PULSAR_MAX_NUMBER_BYTES];
    size_t number_bytes = (size_t)settings->number_bits / 8;

    if (board_random(number, number_bytes) != 0) {
        return -1;
    }
    return pulsar_build_pulse(key, unix_seconds, settings->interval_seconds, number, number_bytes,
                              pulse, pulse_size);
}

static int wait_until_clock_is_set(int64_t *now_ms) {
    bool is_set;
    bool has_waited = false;

    for (;;) {
        if (board_clock(now_ms, &is_set) != 0) {
            return -1;
        }
        if (is_set) {
            break;
        }
        if (!has_waited) {
            board_log("Waiting for the network to set the clock");
            has_waited = true;
        }
        board_wait_until(*now_ms + MS_PER_SECOND);
    }
    if (has_waited) {
        board_log("The clock is set");
    }
    return 0;
}

static void send_to_every_destination(const pulsar_settings *settings, const char *pulse_time,
                                      const char *pulse, size_t pulse_length) {
    for (int i = 0; i < settings->url_count; i++) {
        if (board_send(i, settings->urls[i], pulse_time, pulse, pulse_length,
                       PULSAR_SEND_TIMEOUT_MS) != 0) {
            pulsar_report_send_result(i, pulse_time, 0, "the send could not start");
        }
    }
}

/* Waits for the next boundary of the interval and reads the clock there. */
static int wait_for_next_pulse_time(int64_t interval_ms, int64_t *pulse_seconds,
                                    bool *is_clock_set) {
    int64_t now_ms;

    if (wait_until_clock_is_set(&now_ms) != 0) {
        return -1;
    }
    board_wait_until((now_ms / interval_ms + 1) * interval_ms);
    if (board_clock(&now_ms, is_clock_set) != 0) {
        return -1;
    }
    *pulse_seconds = now_ms / MS_PER_SECOND;
    return 0;
}

int pulsar_run(const pulsar_device_key *key, const pulsar_settings *settings,
               const pulsar_run_options *options) {
    static char pulse[PULSAR_PULSE_SIZE];
    char pulse_time[PULSAR_TIME_SIZE];
    int64_t interval_ms = (int64_t)settings->interval_seconds * MS_PER_SECOND;
    int64_t pulse_seconds;
    int64_t last_pulse_seconds = 0;
    int64_t next_totals_seconds = 0;
    int64_t pulse_count = 0;
    bool is_generator_failing = false;
    bool is_clock_set;

    memset(destination_logs, 0, sizeof(destination_logs));
    log_every_send = options->log_every_send;

    while (options->pulse_limit == 0 || pulse_count < options->pulse_limit) {
        if (wait_for_next_pulse_time(interval_ms, &pulse_seconds, &is_clock_set) != 0) {
            return -1;
        }
        /* The network can step the clock back. The time of a pulse only moves forward. */
        if (!is_clock_set || pulse_seconds <= last_pulse_seconds) {
            continue;
        }
        pulsar_format_time(pulse_seconds, pulse_time);

        int pulse_length = pulsar_draw_pulse(key, settings, pulse_seconds, pulse, sizeof(pulse));
        if (pulse_length < 0) {
            if (!is_generator_failing) {
                board_log("%s  no pulse: the random generator failed", pulse_time);
            }
            is_generator_failing = true;
            continue;
        }
        if (is_generator_failing) {
            board_log("%s  the random generator works again", pulse_time);
        }
        is_generator_failing = false;
        last_pulse_seconds = pulse_seconds;
        pulse_count++;

        send_to_every_destination(settings, pulse_time, pulse, (size_t)pulse_length);

        if (next_totals_seconds == 0) {
            next_totals_seconds = (pulse_seconds / SECONDS_PER_HOUR + 1) * SECONDS_PER_HOUR;
        } else if (pulse_seconds >= next_totals_seconds) {
            log_and_reset_totals(settings, pulse_time);
            next_totals_seconds = (pulse_seconds / SECONDS_PER_HOUR + 1) * SECONDS_PER_HOUR;
        }
    }

    /* Lets the last sends finish. */
    board_wait_until((last_pulse_seconds * MS_PER_SECOND) + PULSAR_SEND_TIMEOUT_MS + MS_PER_SECOND);
    return 0;
}
