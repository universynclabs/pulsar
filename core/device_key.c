#include <stdio.h>
#include <string.h>

#include <sodium.h>

#include "board.h"
#include "pulsar.h"

/* Room for the hex, a line ending and the ending zero. */
#define STORED_SEED_SIZE (PULSAR_HEX_SIZE(PULSAR_SEED_BYTES) + 2)

int pulsar_device_key_from_seed(pulsar_device_key *key, const uint8_t seed[PULSAR_SEED_BYTES]) {
    return crypto_sign_seed_keypair(key->public_key, key->secret_key, seed);
}

static int read_stored_seed(uint8_t seed[PULSAR_SEED_BYTES], bool *is_stored) {
    char seed_hex[STORED_SEED_SIZE];

    if (board_storage_read(BOARD_DEVICE_KEY_NAME, seed_hex, sizeof(seed_hex), is_stored) != 0) {
        return -1;
    }
    if (!*is_stored) {
        return 0;
    }
    seed_hex[strcspn(seed_hex, "\r\n")] = '\0';
    int result = pulsar_hex_decode(seed_hex, seed, PULSAR_SEED_BYTES);
    sodium_memzero(seed_hex, sizeof(seed_hex));
    return result;
}

static int create_and_store_seed(uint8_t seed[PULSAR_SEED_BYTES]) {
    char seed_hex[PULSAR_HEX_SIZE(PULSAR_SEED_BYTES)];
    char seed_line[STORED_SEED_SIZE];

    if (board_random(seed, PULSAR_SEED_BYTES) != 0) {
        return -1;
    }
    pulsar_hex_encode(seed, PULSAR_SEED_BYTES, seed_hex);
    snprintf(seed_line, sizeof(seed_line), "%s\n", seed_hex);
    int result = board_storage_write(BOARD_DEVICE_KEY_NAME, seed_line, true);
    sodium_memzero(seed_hex, sizeof(seed_hex));
    sodium_memzero(seed_line, sizeof(seed_line));
    return result;
}

int pulsar_device_key_load_or_create(pulsar_device_key *key, bool *was_created) {
    uint8_t seed[PULSAR_SEED_BYTES];
    bool is_stored;

    *was_created = false;
    if (read_stored_seed(seed, &is_stored) != 0) {
        /* The key is the identity of the Pulsar. Only a missing key is ever created. */
        board_log("The device key is stored but cannot be read. No new key is created.");
        return -1;
    }
    if (!is_stored) {
        if (create_and_store_seed(seed) != 0) {
            return -1;
        }
        *was_created = true;
    }

    int result = pulsar_device_key_from_seed(key, seed);
    sodium_memzero(seed, sizeof(seed));
    return result;
}
