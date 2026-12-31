# Porting a mode

Each FLDigi modem class becomes one module. The port keeps behavior
true to the upstream release; where float precision or structure
forces a difference, the test vectors pin the accepted behavior.

## Checklist

- `include/fldigi/<mode>.h` — public API following `conventions.md`
- `src/<mode>.c` — implementation; no platform headers
- `tests/test_<mode>.c` — registered with CTest, following
  `tests/README.md`
- `tests/vectors/` — trimmed reference vectors committed beside
  the test; the full batteries regenerate them in temporary
  directories. Transmit audio ships as standard `.wav` files with a
  `<mode>_meta.inc` carrying sample rates and unpadded lengths; small
  transcript tables stay as `.inc` sources
- Upstream credit in every ported file: the FLDigi authors, the source
  file, and the release it was ported from
- A section in the README status naming the modules and what
  stays out

## Reference vectors

Each case renders procedurally: the upstream C++ modem
renders transmit audio in a temporary harness with its
application globals stubbed, and the suite feeds the
same bytes through the port. Trimmed transmit audio ships as
committed `.wav` files the tests load at runtime through
`wav_load_s16`, keeping the vectors reusable outside the
suite; the oracle itself never enters the repository. Cross
checks run both directions: upstream audio through the port
receiver, and port audio through the upstream
receiver. The shared test helper (`tests/wav.c`)
reads reference audio, and `tools/wavinfo`
inspects a vector from the command line.

## Test bar

Modem tests feed reference audio through the public API and
compare against the transcript exactly. When float precision makes
bit-identical output impossible, the vectors still pin the accepted
output: update a transcript only from upstream behavior, never to
match the port.

## Modes

Ported modes are listed in the README status with their
module sets. `sync.md` records the deliberate deviations a
re-diff against upstream would flag.
