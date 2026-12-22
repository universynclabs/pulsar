#ifndef PULSAR_BOARD_RASPBERRY_PI_H
#define PULSAR_BOARD_RASPBERRY_PI_H

#include <stdbool.h>

#define BOARD_RASPBERRY_PI_HARDWARE_RANDOM_DEVICE "/dev/hwrng"
#define BOARD_RASPBERRY_PI_DEFAULT_DIRECTORY "/var/lib/pulsar"

typedef struct {
    const char *directory; /* holds the device key and the settings */
#ifdef PULSAR_DEVELOPMENT
    const char *random_device; /* replaces the hardware generator */
    bool trust_clock;          /* skips asking Linux whether the network set the clock */
#endif
} board_raspberry_pi_options;

int board_raspberry_pi_start(const board_raspberry_pi_options *options);

#endif
