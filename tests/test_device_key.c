#include <string.h>

#include "../core/pulsar.h"
#include "check.h"
#include "fake_board.h"

static void test_created_once(void) {
    pulsar_device_key created_key;
    pulsar_device_key loaded_key;
    bool was_created;

    fake_board_reset();
    CHECK(pulsar_device_key_load_or_create(&created_key, &was_created) == 0 && was_created);
    CHECK(strlen(fake.stored_device_key) == PULSAR_SEED_BYTES * 2 + 1);

    CHECK(pulsar_device_key_load_or_create(&loaded_key, &was_created) == 0 && !was_created);
    CHECK(memcmp(created_key.public_key, loaded_key.public_key, PULSAR_PUBLIC_KEY_BYTES) == 0);
}

static void test_damaged_key_stops(void) {
    pulsar_device_key key;
    bool was_created;

    fake_board_reset();
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) == 0);
    fake.stored_device_key[3] = 'x';
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) != 0 && !was_created);
}

/* A key that cannot be read is never replaced by a new one. */
static void test_unreadable_key_is_kept(void) {
    pulsar_device_key key;
    char stored_before[FAKE_STORED_TEXT_SIZE];
    bool was_created;

    fake_board_reset();
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) == 0);
    snprintf(stored_before, sizeof(stored_before), "%s", fake.stored_device_key);

    fake.is_storage_failing = true;
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) != 0 && !was_created);
    CHECK(strcmp(stored_before, fake.stored_device_key) == 0);
}

static void test_no_key_without_generator(void) {
    pulsar_device_key key;
    bool was_created;

    fake_board_reset();
    fake.is_generator_failing = true;
    CHECK(pulsar_device_key_load_or_create(&key, &was_created) != 0 && !was_created);
    CHECK(!fake.has_stored_device_key);
}

void test_device_key(void) {
    test_created_once();
    test_damaged_key_stops();
    test_unreadable_key_is_kept();
    test_no_key_without_generator();
}
