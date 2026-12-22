# make                      build/pulsar-generic
# make PROFILE=universync   build/pulsar-universync
# make DEVELOPMENT=1        build/pulsar-generic-dev, with the development options
# make dev                  build and run the development build from .pulsar
# make install              install the build on a Raspberry Pi, with sudo
# make test                 unit tests, both profiles
# make test SANITIZERS=     the same, without the checkers of the compiler
# make format               apply clang-format
# make lint                 clang-format and clang-tidy, no change
# make check                lint, build both profiles, test

PROFILE ?= generic
CC ?= cc
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror
CFLAGS += -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -D_DARWIN_C_SOURCE

ifdef DEVELOPMENT
CFLAGS += -DPULSAR_DEVELOPMENT
SUFFIX := -dev
endif

# libsodium: pkg-config, then Homebrew, then the default paths.
SODIUM_CFLAGS := $(shell pkg-config --cflags libsodium 2>/dev/null)
SODIUM_LIBS := $(shell pkg-config --libs libsodium 2>/dev/null)
ifeq ($(SODIUM_LIBS),)
BREW_SODIUM := $(shell brew --prefix libsodium 2>/dev/null)
ifneq ($(BREW_SODIUM),)
SODIUM_CFLAGS := -I$(BREW_SODIUM)/include
SODIUM_LIBS := -L$(BREW_SODIUM)/lib -lsodium
else
SODIUM_LIBS := -lsodium
endif
endif
CURL_CFLAGS := $(shell pkg-config --cflags libcurl 2>/dev/null)
CURL_LIBS := $(shell pkg-config --libs libcurl 2>/dev/null)
ifeq ($(CURL_LIBS),)
CURL_LIBS := -lcurl
endif

CORE := core/hex.c core/pulse.c core/device_key.c core/settings.c core/run.c
BOARD := boards/raspberry-pi/board.c boards/raspberry-pi/main.c
PROFILES := profiles/generic.c profiles/universync.c
TESTS := tests/main.c tests/fake_board.c tests/test_pulse.c tests/test_device_key.c \
	tests/test_settings.c tests/test_run.c
HEADERS := core/pulsar.h core/board.h boards/raspberry-pi/board_raspberry_pi.h tests/check.h tests/fake_board.h
SOURCES := $(CORE) $(BOARD) $(PROFILES) $(TESTS)

build/pulsar-$(PROFILE)$(SUFFIX): $(CORE) $(BOARD) profiles/$(PROFILE).c $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SODIUM_CFLAGS) $(CURL_CFLAGS) -o $@ $(CORE) $(BOARD) profiles/$(PROFILE).c $(SODIUM_LIBS) $(CURL_LIBS)

# The tests run with the memory and undefined behaviour checkers of the compiler.
SANITIZERS := -g -fsanitize=address,undefined -fno-sanitize-recover=all

build/test-%: $(TESTS) $(CORE) profiles/%.c $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZERS) $(SODIUM_CFLAGS) -o $@ $(TESTS) $(CORE) profiles/$*.c $(SODIUM_LIBS)

DEVELOPMENT_DIRECTORY := .pulsar
DEVELOPMENT_URL := http://localhost:8787/

dev:
	$(MAKE) PROFILE=generic DEVELOPMENT=1
	@mkdir -p $(DEVELOPMENT_DIRECTORY)
	@test -f $(DEVELOPMENT_DIRECTORY)/pulsar.conf || \
		echo "url = $(DEVELOPMENT_URL)" > $(DEVELOPMENT_DIRECTORY)/pulsar.conf
	build/pulsar-generic-dev run --dir $(DEVELOPMENT_DIRECTORY) --random-device /dev/urandom \
		--trust-clock --verbose

install: build/pulsar-$(PROFILE)$(SUFFIX)
	boards/raspberry-pi/install.sh $<

test: build/test-generic build/test-universync
	./build/test-generic
	./build/test-universync

format:
	clang-format -i $(SOURCES) $(HEADERS)

lint:
	clang-format --dry-run --Werror $(SOURCES) $(HEADERS)
	clang-tidy --quiet $(SOURCES) -- $(CFLAGS) $(SODIUM_CFLAGS) $(CURL_CFLAGS)
	clang-tidy --quiet $(BOARD) -- $(CFLAGS) -DPULSAR_DEVELOPMENT $(SODIUM_CFLAGS) $(CURL_CFLAGS)

check: lint
	$(MAKE) PROFILE=generic
	$(MAKE) PROFILE=universync
	$(MAKE) DEVELOPMENT=1
	$(MAKE) test

clean:
	rm -rf build

.PHONY: dev install test format lint check clean
