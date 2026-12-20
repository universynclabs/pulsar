#include "pulsar.h"

void pulsar_hex_encode(const uint8_t *bytes, size_t byte_count, char *hex) {
    static const char digits[] = "0123456789abcdef";

    for (size_t i = 0; i < byte_count; i++) {
        hex[i * 2] = digits[bytes[i] >> 4];
        hex[i * 2 + 1] = digits[bytes[i] & 0x0f];
    }
    hex[byte_count * 2] = '\0';
}

static int hex_digit_value(char digit) {
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    if (digit >= 'a' && digit <= 'f') {
        return digit - 'a' + 10;
    }
    return -1;
}

/* Accepts exactly byte_count bytes of lower case hex. */
int pulsar_hex_decode(const char *hex, uint8_t *bytes, size_t byte_count) {
    for (size_t i = 0; i < byte_count; i++) {
        int high = hex_digit_value(hex[i * 2]);
        if (high < 0) {
            return -1;
        }
        int low = hex_digit_value(hex[i * 2 + 1]);
        if (low < 0) {
            return -1;
        }
        bytes[i] = (uint8_t)(high * 16 + low);
    }
    return hex[byte_count * 2] == '\0' ? 0 : -1;
}
