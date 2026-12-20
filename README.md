# Pulsar

A Pulsar draws a random number from a hardware generator at every interval, signs it and sends it. That is its only job.

## Pulse

One small JSON message, sent as an HTTP `POST`.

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

`time` is ISO 8601 in UTC, to the second. The `Z` at the end means UTC.

The public key, the number and the signature are lower case hex, as in public randomness beacons.

The signature is Ed25519 over the five other values, in this order, one per line.

## Rules

- **Hardware randomness only.** The number goes into the pulse as the generator gave it. The Pulsar checks at every draw that the generator is the one inside the chip, and sends nothing otherwise.
- **Pure sender.** Each pulse is sent once, live. A lost pulse is never sent later.
- **The device key stays on the device.** It is created at first start. Only the public half is shown.
- **Exact time.** The time of a pulse is its identity. Nothing is sent until the network has set the clock, and time only moves forward.
- **Up to three web addresses.** A slow one never delays the others.
- **Manual updates.** A Pulsar never updates itself.

## Boards

| Family       | Status      | Boards                                                     |
| ------------ | ----------- | ---------------------------------------------------------- |
| Raspberry Pi | Works       | Any model with Raspberry Pi OS and `/dev/hwrng`            |
| ESP32        | Planned     | Any ESP32 board                                            |

Reference boards: Raspberry Pi 4, M5Stack AtomS3 Lite, M5Stack Atom Matrix, M5Stack CoreS3 Lite.

Tested on: Raspberry Pi 4.

How-to: [Raspberry Pi](boards/raspberry-pi/README.md)

## Build

Needs a C compiler, libsodium and libcurl. `make check` also needs clang-format and clang-tidy.

```bash
make                      # build/pulsar-generic
make PROFILE=universync   # build/pulsar-universync
make check                # lint, build and test
```

A profile only sets the defaults. The universync profile sends to the Universync service with no settings.

## Run

```bash
pulsar key    # show the public key
pulsar once   # draw one pulse and print it
pulsar run    # draw, sign and send at every interval
```

Settings live in `pulsar.conf`, next to `device.key`, in `/var/lib/pulsar` or the folder given with `--dir`. Every line is optional except one `url` on the generic profile.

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

## Development

A normal build reads only the hardware generator and refuses to start without it. A development build can read its numbers elsewhere, and says so at every start.

```bash
brew install libsodium   # macOS
make DEVELOPMENT=1
mkdir -p .pulsar && echo "url = http://localhost:8787/" > .pulsar/pulsar.conf
build/pulsar-generic-dev run --dir .pulsar --random-device /dev/urandom --verbose
```

On Linux, add `--trust-clock` if the Pulsar keeps waiting for the clock.

## Code

```
core/       plain C, the same on every board
boards/     one layer per family, behind core/board.h
profiles/   the defaults of each build
tests/      unit tests of the core
```

Rules for contributors are in [AGENTS.md](AGENTS.md).

## Licence

MIT
