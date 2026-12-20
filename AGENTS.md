# AGENTS.md

Rules for anyone who changes this code, human or AI.

Pulsar is firmware that draws a random number from a hardware generator, signs it and sends it. See `README.md`.

## Commands

```bash
make check    # lint, build both profiles, run the tests
make format   # apply clang-format
```

Every change passes `make check`.

## Code

- Readable and maintainable come first. Short functions that do one thing.
- C11, formatted by clang-format, checked by clang-tidy. Warnings are errors.
- `core/` is plain C and knows no board. Anything specific to a board lives in `boards/`, behind `core/board.h`.
- No new dependency. libsodium everywhere, libcurl on Linux, nothing else.
- Functions return 0 on success and -1 on failure, unless they return a length.
- Core changes come with a test in `tests/`.

## Names

- Full words in `snake_case`. No abbreviations.
- Public functions of the core start with `pulsar_`, those of a board with `board_`.
- Constants are `UPPER_CASE` and carry their unit: `_MS`, `_SECONDS`, `_BYTES`, `_BITS`.
- `_SIZE` counts the ending zero of a text. `_LENGTH` does not.
- Booleans read as a fact: `is_set`, `has_waited`, `was_created`.
- No magic number. Give it a name.

## Comments

- Minimal. Obvious code gets no comment.
- A comment says why, or states a rule the code cannot show.
- A comment describes the code as it is. It never mentions a past choice, a change or a decision.

## Never

- Change a pulse without raising its `version`. A pulse is its six fields, their lower case hex and the text that is signed.
- Mix anything into the number, or read it from anything but the hardware generator by default.
- Send, log or copy the secret half of the device key.
- Keep a pulse to send it later, or send it twice to the same address.
- Make a Pulsar update itself.

## Documents

Plain English, short, standalone. No em dashes and no semicolons.
