/* Universync profile: sends to the Universync service by default. */
#include "../core/pulsar.h"

const pulsar_profile pulsar_active_profile = {
    .name = "universync",
    .default_url = "https://pulse.universync.com/",
    .default_number_bits = 1024,
    .default_interval_seconds = 1,
};
