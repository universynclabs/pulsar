/* Board layer for the Raspberry Pi. It also runs on any Linux or macOS computer. */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/sysmacros.h>
#include <sys/timex.h>
#endif

#include <curl/curl.h>

#include "../../core/board.h"
#include "../../core/pulsar.h"
#include "board_raspberry_pi.h"

#define MS_PER_SECOND 1000
#define NS_PER_MS 1000000
#define MAX_POLL_MS 250
#define PATH_SIZE 512
#define RESPONSE_BODY_SIZE 96

/* The device numbers Linux gives to its hardware random generator. */
#define HARDWARE_RANDOM_MAJOR 10
#define HARDWARE_RANDOM_MINOR 183
#define ACTIVE_GENERATOR_PATH "/sys/class/misc/hw_random/rng_current"
#define PLATFORM_DEVICES_PATH "/sys/bus/platform/devices"
#define GENERATOR_NAME_SIZE 64

/* The drivers of the generators inside the main chip of a Raspberry Pi. */
static const char *const trusted_drivers[] = {"iproc-rng200", "bcm2835-rng"};

typedef struct {
    int destination;
    char pulse_time[PULSAR_TIME_SIZE];
    char response_body[RESPONSE_BODY_SIZE];
    size_t response_length;
    char error[CURL_ERROR_SIZE];
} request;

static board_raspberry_pi_options options;
static int random_device_fd = -1;
static bool was_generator_trusted = true;
static CURLM *requests_in_flight;
static struct curl_slist *request_headers;

static bool uses_hardware_generator(void) {
#ifdef PULSAR_DEVELOPMENT
    return options.random_device == NULL;
#else
    return true;
#endif
}

static int read_active_generator(char name[GENERATOR_NAME_SIZE]) {
    FILE *file = fopen(ACTIVE_GENERATOR_PATH, "r");

    if (file == NULL) {
        return -1;
    }
    bool is_read = fgets(name, GENERATOR_NAME_SIZE, file) != NULL;
    fclose(file);
    if (!is_read) {
        return -1;
    }
    name[strcspn(name, "\n")] = '\0';
    return 0;
}

static bool is_trusted_driver(const char *driver) {
    for (size_t i = 0; i < sizeof(trusted_drivers) / sizeof(trusted_drivers[0]); i++) {
        if (strcmp(driver, trusted_drivers[i]) == 0) {
            return true;
        }
    }
    return false;
}

/*
 * Linux names the active generator after its driver or after its device.
 * The driver of that device names the chip.
 */
static bool is_trusted_generator(const char *name) {
    char driver_link[PATH_SIZE];
    char driver_path[PATH_SIZE];

    if (is_trusted_driver(name)) {
        return true;
    }
    if (name[0] == '\0' || strchr(name, '/') != NULL) {
        return false;
    }
    int written =
        snprintf(driver_link, sizeof(driver_link), "%s/%s/driver", PLATFORM_DEVICES_PATH, name);
    if (written < 0 || (size_t)written >= sizeof(driver_link)) {
        return false;
    }
    ssize_t length = readlink(driver_link, driver_path, sizeof(driver_path) - 1);
    if (length <= 0) {
        return false;
    }
    driver_path[length] = '\0';

    const char *last_slash = strrchr(driver_path, '/');
    return is_trusted_driver(last_slash != NULL ? last_slash + 1 : driver_path);
}

/*
 * Fails unless Linux reads its numbers from a generator inside the chip.
 * Logs only when the answer changes: this runs at every draw.
 */
static int check_active_generator(void) {
    char name[GENERATOR_NAME_SIZE] = "unknown";
    bool is_trusted = read_active_generator(name) == 0 && is_trusted_generator(name);

    if (is_trusted != was_generator_trusted) {
        if (is_trusted) {
            board_log("The random generator \"%s\" is a trusted hardware generator again", name);
        } else {
            board_log("The random generator \"%s\" is not a trusted hardware generator", name);
        }
        was_generator_trusted = is_trusted;
    }
    return is_trusted ? 0 : -1;
}

/* Fails unless the open device is the hardware random generator of Linux itself. */
static int check_random_device(void) {
#ifdef __linux__
    struct stat device;

    if (fstat(random_device_fd, &device) == 0 && S_ISCHR(device.st_mode) &&
        major(device.st_rdev) == HARDWARE_RANDOM_MAJOR &&
        minor(device.st_rdev) == HARDWARE_RANDOM_MINOR) {
        return 0;
    }
#endif
    board_log("%s is not the hardware random generator", BOARD_RASPBERRY_PI_HARDWARE_RANDOM_DEVICE);
    return -1;
}

static int open_random_device(void) {
    const char *path = BOARD_RASPBERRY_PI_HARDWARE_RANDOM_DEVICE;

#ifdef PULSAR_DEVELOPMENT
    if (options.random_device != NULL) {
        path = options.random_device;
        board_log("WARNING: development build, numbers come from %s", path);
    }
#endif
    random_device_fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (random_device_fd < 0) {
        board_log("Cannot open %s: %s", path, strerror(errno));
        return -1;
    }
    if (!uses_hardware_generator()) {
        return 0;
    }
    return check_random_device() == 0 && check_active_generator() == 0 ? 0 : -1;
}

int board_raspberry_pi_start(const board_raspberry_pi_options *chosen_options) {
    options = *chosen_options;

    if (mkdir(options.directory, S_IRWXU) != 0 && errno != EEXIST) {
        board_log("Cannot create %s: %s", options.directory, strerror(errno));
        return -1;
    }
    if (open_random_device() != 0) {
        return -1;
    }
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != 0) {
        return -1;
    }
    requests_in_flight = curl_multi_init();
    request_headers = curl_slist_append(NULL, "Content-Type: application/json");
    return requests_in_flight != NULL && request_headers != NULL ? 0 : -1;
}

/* The active generator is checked at every draw: Linux lets it be switched while running. */
int board_random(uint8_t *bytes, size_t byte_count) {
    size_t filled = 0;

    if (uses_hardware_generator() && check_active_generator() != 0) {
        return -1;
    }
    while (filled < byte_count) {
        ssize_t read_count = read(random_device_fd, bytes + filled, byte_count - filled);
        if (read_count > 0) {
            filled += (size_t)read_count;
        } else if (read_count == 0 || errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

static bool is_clock_synchronized(void) {
#ifdef __linux__
    struct timex clock_state = {0};

    return adjtimex(&clock_state) != TIME_ERROR && (clock_state.status & STA_UNSYNC) == 0;
#else
    return true;
#endif
}

int board_clock(int64_t *unix_ms, bool *is_set) {
    struct timespec now;

    if (clock_gettime(CLOCK_REALTIME, &now) != 0) {
        return -1;
    }
    *unix_ms = (int64_t)now.tv_sec * MS_PER_SECOND + now.tv_nsec / NS_PER_MS;
    *is_set = is_clock_synchronized();
#ifdef PULSAR_DEVELOPMENT
    *is_set = *is_set || options.trust_clock;
#endif
    return 0;
}

static size_t store_response_body(char *data, size_t size, size_t count, void *user_data) {
    request *req = user_data;
    size_t free_space = sizeof(req->response_body) - 1 - req->response_length;
    size_t stored = size * count < free_space ? size * count : free_space;

    memcpy(req->response_body + req->response_length, data, stored);
    req->response_length += stored;
    return size * count;
}

static void report_and_free(CURL *handle, CURLcode result) {
    request *req = NULL;
    long http_status = 0;

    curl_easy_getinfo(handle, CURLINFO_PRIVATE, (char **)&req);
    curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &http_status);

    if (result == CURLE_OK) {
        req->response_body[req->response_length] = '\0';
        pulsar_report_send_result(req->destination, req->pulse_time, (int)http_status,
                                  req->response_body);
    } else {
        const char *reason = req->error[0] != '\0' ? req->error : curl_easy_strerror(result);
        pulsar_report_send_result(req->destination, req->pulse_time, 0, reason);
    }

    curl_multi_remove_handle(requests_in_flight, handle);
    curl_easy_cleanup(handle);
    free(req);
}

static void advance_requests(void) {
    int running_count;
    int remaining_messages;
    CURLMsg *message;

    curl_multi_perform(requests_in_flight, &running_count);
    while ((message = curl_multi_info_read(requests_in_flight, &remaining_messages)) != NULL) {
        if (message->msg == CURLMSG_DONE) {
            report_and_free(message->easy_handle, message->data.result);
        }
    }
}

void board_wait_until(int64_t unix_ms) {
    for (;;) {
        int64_t now_ms;
        bool is_set;

        advance_requests();
        if (board_clock(&now_ms, &is_set) != 0 || now_ms >= unix_ms) {
            return;
        }
        /* Short polls notice a clock that the network has just corrected. */
        int64_t remaining_ms = unix_ms - now_ms;
        int poll_ms = remaining_ms < MAX_POLL_MS ? (int)remaining_ms : MAX_POLL_MS;
        curl_multi_poll(requests_in_flight, NULL, 0, poll_ms, NULL);
    }
}

int board_send(int destination, const char *url, const char *pulse_time, const char *body,
               size_t body_length, int timeout_ms) {
    CURL *handle = curl_easy_init();
    request *req = calloc(1, sizeof(*req));

    if (handle == NULL || req == NULL) {
        curl_easy_cleanup(handle);
        free(req);
        return -1;
    }
    req->destination = destination;
    snprintf(req->pulse_time, sizeof(req->pulse_time), "%s", pulse_time);

    curl_easy_setopt(handle, CURLOPT_URL, url);
    curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, (long)body_length);
    curl_easy_setopt(handle, CURLOPT_COPYPOSTFIELDS, body);
    curl_easy_setopt(handle, CURLOPT_HTTPHEADER, request_headers);
    curl_easy_setopt(handle, CURLOPT_USERAGENT, "pulsar/" PULSAR_FIRMWARE_VERSION);
    curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, (long)timeout_ms);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, store_response_body);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, req);
    curl_easy_setopt(handle, CURLOPT_ERRORBUFFER, req->error);
    curl_easy_setopt(handle, CURLOPT_PRIVATE, req);

    if (curl_multi_add_handle(requests_in_flight, handle) != CURLM_OK) {
        curl_easy_cleanup(handle);
        free(req);
        return -1;
    }
    return 0;
}

static int storage_path(const char *name, char path[PATH_SIZE]) {
    int length = snprintf(path, PATH_SIZE, "%s/%s", options.directory, name);

    return length < 0 || length >= PATH_SIZE ? -1 : 0;
}

int board_storage_read(const char *name, char *text, size_t text_size, bool *is_stored) {
    char path[PATH_SIZE];

    *is_stored = false;
    text[0] = '\0';
    if (storage_path(name, path) != 0) {
        return -1;
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return errno == ENOENT ? 0 : -1;
    }
    size_t length = fread(text, 1, text_size - 1, file);
    bool is_complete = ferror(file) == 0 && fgetc(file) == EOF;
    fclose(file);
    if (!is_complete) {
        return -1;
    }
    text[length] = '\0';
    *is_stored = true;
    return 0;
}

/* Writes a new file, then renames it, so a power cut never leaves half a file. */
int board_storage_write(const char *name, const char *text, bool is_secret) {
    char path[PATH_SIZE];
    char new_path[PATH_SIZE + sizeof(".new")];

    if (storage_path(name, path) != 0) {
        return -1;
    }
    snprintf(new_path, sizeof(new_path), "%s.new", path);

    mode_t mode = is_secret ? S_IRUSR | S_IWUSR : S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH;
    int fd = open(new_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
    if (fd < 0) {
        return -1;
    }
    size_t length = strlen(text);
    bool is_written = write(fd, text, length) == (ssize_t)length && fsync(fd) == 0;
    is_written = close(fd) == 0 && is_written;
    if (!is_written || rename(new_path, path) != 0) {
        unlink(new_path);
        return -1;
    }
    return 0;
}

void board_log(const char *format, ...) {
    va_list arguments;

    va_start(arguments, format);
    vfprintf(stderr, format, arguments);
    va_end(arguments);
    fputc('\n', stderr);
}
