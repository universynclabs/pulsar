#ifndef PULSAR_TEST_CHECK_H
#define PULSAR_TEST_CHECK_H

#include <stdio.h>

extern int failure_count;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition);                          \
            failure_count++;                                                                       \
        }                                                                                          \
    } while (0)

void test_pulse(void);
void test_device_key(void);
void test_settings(void);
void test_run(void);

#endif
