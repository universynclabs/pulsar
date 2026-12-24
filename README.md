# Pulsar

Pulsar is firmware for small boards. At a fixed interval, it reads a random number from the hardware generator of the board, signs it and sends it to a web address.

Runs on Raspberry Pi. ESP32 is planned.

## Boards

| Family       | Status      | Supported                                                  |
| ------------ | ----------- | ---------------------------------------------------------- |
| Raspberry Pi | Works       | Any model with Raspberry Pi OS and `/dev/hwrng`            |
| ESP32        | Planned     | Any ESP32 board                                            |

Reference boards: Raspberry Pi 4, M5Stack AtomS3 Lite, M5Stack Atom Matrix, M5Stack CoreS3 Lite.

Tested on: Raspberry Pi 4.

How-to: [Raspberry Pi](boards/raspberry-pi/README.md)

## Build

Requires a C compiler, libsodium and libcurl. On macOS: `brew install libsodium`.

```bash
make                      # build/pulsar-generic
make PROFILE=universync   # build/pulsar-universync
```

A profile sets the default settings of a build. The universync profile sets the Universync service as the default `url`.

## Settings

Settings are read from `pulsar.conf`, in the same folder as `device.key`: `/var/lib/pulsar`, or the folder given with `--dir`. All settings are optional. The generic profile requires one `url`.

```
url = https://example.com/pulse
number_bits = 1024
interval_seconds = 1
```

| Setting            | Allowed                          |
| ------------------ | -------------------------------- |
| `url`              | 1 to 3 lines                     |
| `number_bits`      | A multiple of 8, from 8 to 4096  |
| `interval_seconds` | 1 to 86400                       |

## Commands

```bash
pulsar key    # show the public key
pulsar once   # print one pulse
pulsar run    # send a pulse at every interval
```

## Pulse

A JSON object, sent as an HTTP `POST`.

```json
{
  "version": 1,
  "public_key": "a3f1c09b...e27d",
  "time": "2000-01-01T00:00:00Z",
  "interval_seconds": 1,
  "random_number": "9f02b7e4c1a8...5d3e",
  "signature": "7be4d1a09c33...01fa"
}
```

| Field              | Value                                            |
| ------------------ | ------------------------------------------------ |
| `version`          | Format version                                   |
| `public_key`       | Ed25519 public key, lower case hex               |
| `time`             | ISO 8601, UTC, one-second resolution             |
| `interval_seconds` | Interval between two pulses                      |
| `random_number`    | Output of the hardware generator, lower case hex |
| `signature`        | Ed25519 signature, lower case hex                |

Signed message: the five other fields in the order above, one per line.

## Behaviour

- **Random source.** The hardware generator of the chip. Its output is sent unmodified. The source is verified before every read. If verification fails, no pulse is sent.
- **Delivery.** One attempt per pulse and per address. No retry, no queue.
- **Device key.** Generated at first start and stored on the board. Only the public key is exposed.
- **Time.** The time identifies the pulse. No pulse is sent while the clock is not synchronized with the network. Pulse time is strictly increasing.
- **Destinations.** 1 to 3 web addresses. Sends are independent.
- **Updates.** Manual. No self-update.

## Development

```bash
make dev     # build and run the development build
make check   # lint, build and test
```

`make check` requires clang-format and clang-tidy.

`make dev` runs the development build from `.pulsar`, with `/dev/urandom` as the random source. Pulses are sent to the `url` in `.pulsar/pulsar.conf`, `http://localhost:8787/` by default.

A standard build exits at start if the hardware generator is not available. A development build accepts another random source and logs it at every start.

```
core/       board-independent C
boards/     one layer per board family, implements core/board.h
profiles/   default settings of each build
tests/      unit tests of the core
```

Contribution rules: [AGENTS.md](AGENTS.md).

## Licence

MIT
