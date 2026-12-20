/* Unit tests of the core. They need no board and no network. Built once per profile. */
#include <sodium.h>

#include "../core/pulsar.h"
#include "check.h"

int failure_count;

int main(void) {
    if (sodium_init() < 0) {
        return 1;
    }
    test_pulse();
    test_device_key();
    test_settings();
    test_run();

    printf("%s profile: %s\n", pulsar_active_profile.name,
           failure_count == 0 ? "all tests passed" : "FAILED");
    return failure_count == 0 ? 0 : 1;
}
