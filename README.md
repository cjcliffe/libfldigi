# libfldigi

A cross-platform plain-C library port of the digital-mode modems from
[FLDigi](http://www.w1hkj.com/) (soundcard modem suite by Dave Freese
W1HKJ and contributors). Unofficial port: the goal is to keep
behavior true to the original authors' intent while making the
modems easy to embed in new radio projects, including
resource-constrained and non-desktop targets.

## Status

### DSP foundation

`complex`, `fft`, `fftfilt`, `window`, and `resample` are
in place.

### Modes

All FLDigi RXTX text modes are ported and verified both
directions against the upstream modems: RTTY, CW,
DominoEX, MFSK, Olivia, Contestia, THOR, the PSK family
(BPSK/QPSK/8PSK, PSKR, multi-carrier, OFDM), THROB, IFKP,
FSQ, DTMF, Feldhell, NAVTEX/SITOR-B, and MT63. Per-mode
scope notes live in `docs/modes.md`.

Out of scope: WEFAX (image-only), packet (dead upstream),
the measurement and analysis modems, and the voice
keyer; see `docs/sync.md`.

Possible follow-up: the RSID mode identifier.

## Layout

- `include/fldigi/` — public C headers, one per module
- `src/` — module implementations plus shared DSP helpers
- `external/` — pristine third-party sources with license and version pin
- `tests/` — test programs registered with CTest
- `tools/` — developer utilities built with the tests
- `docs/` — usage guide, API conventions, per-mode guide,
  and porting and upstream-sync notes

## Build

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Requires CMake 3.14 or newer and a C99 compiler. Set
`-DFLDIGI_BUILD_TESTS=OFF` to skip the tests.

## License

GNU General Public License v3.0 or later; see `LICENSE`. This is a
derivative of FLDigi and carries the same license.
