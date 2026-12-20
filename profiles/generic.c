/* Generic profile: no default web address. */
#include "../core/pulsar.h"

const pulsar_profile pulsar_active_profile = {
    .name = "generic",
    .default_url = NULL,
    .default_number_bits = 1024,
    .default_interval_seconds = 1,
};
