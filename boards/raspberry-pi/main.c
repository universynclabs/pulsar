#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sodium.h>

#include "../../core/board.h"
#include "../../core/pulsar.h"
#include "board_raspberry_pi.h"

#ifdef PULSAR_DEVELOPMENT
#define BUILD_KIND ", development build"
#else
#define BUILD_KIND ""
#endif

typedef enum { COMMAND_RUN, COMMAND_KEY, COMMAND_ONCE, COMMAND_VERSION, COMMAND_HELP } command;

typedef struct {
    command command;
    board_raspberry_pi_options board;
    pulsar_run_options run;
} arguments;

static const char usage[] =
    "Usage: pulsar [command] [options]\n"
    "\n"
    "Commands:\n"
    "  run       draw, sign and send a pulse at every interval (default)\n"
    "  key       show the public key\n"
    "  once      draw one pulse, print it, send nothing\n"
    "  version   show the firmware version\n"
    "\n"
    "Options:\n"
    "  --dir PATH             folder of the device key and the settings\n"
    "  --verbose              log every send\n"
#ifdef PULSAR_DEVELOPMENT
    "\n"
    "Development build only:\n"
    "  --random-device PATH   read numbers from PATH, not from the hardware generator\n"
    "  --trust-clock          do not wait for the network to set the clock\n"
    "  --count N              stop after N pulses\n"
#endif
    ;

static int parse_command(const char *name, command *parsed) {
    static const struct {
        const char *name;
        command command;
    } commands[] = {
        {"run", COMMAND_RUN},         {"key", COMMAND_KEY},   {"once", COMMAND_ONCE},
        {"version", COMMAND_VERSION}, {"help", COMMAND_HELP},
    };

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        if (strcmp(name, commands[i].name) == 0) {
            *parsed = commands[i].command;
            return 0;
        }
    }
    return -1;
}

static bool apply_flag(arguments *args, const char *option) {
    if (strcmp(option, "--verbose") == 0) {
        args->run.log_every_send = true;
        return true;
    }
    if (strcmp(option, "--help") == 0) {
        args->command = COMMAND_HELP;
        return true;
    }
#ifdef PULSAR_DEVELOPMENT
    if (strcmp(option, "--trust-clock") == 0) {
        args->board.trust_clock = true;
        return true;
    }
#endif
    return false;
}

#ifdef PULSAR_DEVELOPMENT
static int parse_count(const char *text, int64_t *count) {
    char *end;
    long long value = strtoll(text, &end, 10);

    if (end == text || *end != '\0' || value < 1) {
        return -1;
    }
    *count = value;
    return 0;
}
#endif

static int apply_option(arguments *args, const char *option, const char *value) {
    if (strcmp(option, "--dir") == 0) {
        args->board.directory = value;
        return 0;
    }
#ifdef PULSAR_DEVELOPMENT
    if (strcmp(option, "--random-device") == 0) {
        args->board.random_device = value;
        return 0;
    }
    if (strcmp(option, "--count") == 0) {
        return parse_count(value, &args->run.pulse_limit);
    }
#endif
    return -1;
}

static int parse_arguments(int argc, char **argv, arguments *args) {
    int i = 1;

    if (i < argc && argv[i][0] != '-') {
        if (parse_command(argv[i], &args->command) != 0) {
            return -1;
        }
        i++;
    }
    while (i < argc) {
        if (apply_flag(args, argv[i])) {
            i++;
        } else if (i + 1 < argc && apply_option(args, argv[i], argv[i + 1]) == 0) {
            i += 2;
        } else {
            return -1;
        }
    }
    return 0;
}

static int print_one_pulse(const pulsar_device_key *key, const pulsar_settings *settings) {
    char pulse[PULSAR_PULSE_SIZE];
    int64_t now_ms;
    bool is_clock_set;

    if (board_clock(&now_ms, &is_clock_set) != 0 ||
        pulsar_draw_pulse(key, settings, now_ms / 1000, pulse, sizeof(pulse)) < 0) {
        board_log("Could not draw a pulse");
        return -1;
    }
    puts(pulse);
    return 0;
}

static void log_startup(const char *public_key_hex, const pulsar_settings *settings) {
    board_log("Pulsar firmware %s, %s profile", PULSAR_FIRMWARE_VERSION,
              pulsar_active_profile.name);
    board_log("Public key: %s", public_key_hex);
    board_log("Sending %d bits every %d s", settings->number_bits, settings->interval_seconds);
    for (int i = 0; i < settings->url_count; i++) {
        board_log("Address %d: %s", i + 1, settings->urls[i]);
    }
}

static int start_pulsar(const arguments *args) {
    pulsar_device_key key;
    pulsar_settings settings;
    char public_key_hex[PULSAR_HEX_SIZE(PULSAR_PUBLIC_KEY_BYTES)];
    char error[PULSAR_ERROR_SIZE];
    bool was_key_created;

    if (sodium_init() < 0 || board_raspberry_pi_start(&args->board) != 0) {
        return -1;
    }
    if (pulsar_device_key_load_or_create(&key, &was_key_created) != 0) {
        board_log("No device key");
        return -1;
    }
    if (was_key_created) {
        board_log("Created the device key in %s", args->board.directory);
    }
    pulsar_hex_encode(key.public_key, PULSAR_PUBLIC_KEY_BYTES, public_key_hex);

    if (args->command == COMMAND_KEY) {
        puts(public_key_hex);
        return 0;
    }
    if (pulsar_settings_load(&settings, error) != 0) {
        board_log("%s/%s: %s", args->board.directory, BOARD_SETTINGS_NAME, error);
        return -1;
    }
    if (args->command == COMMAND_ONCE) {
        return print_one_pulse(&key, &settings);
    }
    log_startup(public_key_hex, &settings);
    return pulsar_run(&key, &settings, &args->run);
}

int main(int argc, char **argv) {
    arguments args = {
        .command = COMMAND_RUN,
        .board = {.directory = BOARD_RASPBERRY_PI_DEFAULT_DIRECTORY},
        .run = {false, 0},
    };

    if (parse_arguments(argc, argv, &args) != 0) {
        fputs(usage, stderr);
        return EXIT_FAILURE;
    }
    if (args.command == COMMAND_HELP) {
        fputs(usage, stdout);
        return EXIT_SUCCESS;
    }
    if (args.command == COMMAND_VERSION) {
        printf("Pulsar firmware %s, %s profile%s\n", PULSAR_FIRMWARE_VERSION,
               pulsar_active_profile.name, BUILD_KIND);
        return EXIT_SUCCESS;
    }
    return start_pulsar(&args) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
