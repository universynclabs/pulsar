# AGENTS.md

Rules for every change to this code.

Pulsar is firmware that reads a random number from a hardware generator, signs it and sends it. See `README.md`.

## Commands

```bash
make check    # lint, build both profiles, run the tests
make format   # apply clang-format
```

Every change passes `make check`.

## Code

- Readability and maintainability first. Short, single-purpose functions.
- C11, formatted by clang-format, checked by clang-tidy. Warnings are errors.
- `core/` is board-independent C. Board-specific code is in `boards/` and implements `core/board.h`.
- Dependencies: libsodium on every board, libcurl on Linux. No other dependency.
- Functions return 0 on success and -1 on failure, unless they return a length.
- Every core change includes a test in `tests/`.

## Names

- Full words in `snake_case`. No abbreviations.
- Public functions of the core start with `pulsar_`, those of a board with `board_`.
- Constants are `UPPER_CASE` and carry their unit: `_MS`, `_SECONDS`, `_BYTES`, `_BITS`.
- `_SIZE` counts the ending zero of a text. `_LENGTH` does not.
- Booleans are named as a fact: `is_set`, `has_waited`, `was_created`.
- No magic number. Every constant is named.

## Comments

- Minimal. Obvious code gets no comment.
- A comment states the reason, or a rule the code cannot show.
- Neutral, factual, technical. The firmware is described by what it does, with no figurative verb.
- A comment describes the code as it is. It never mentions a past choice, a change or a decision.

## Never

- Change a pulse without raising its `version`. A pulse is its six fields, their lower case hex and the text that is signed.
- Modify the output of the generator, or read the number from another source in a standard build.
- Send, log or copy the secret half of the device key.
- Queue or retry a pulse, or send it twice to the same address.
- Add self-update.

## Documents

Plain English, short, standalone. Neutral, factual, technical, as in a datasheet. No em dashes and no semicolons.
