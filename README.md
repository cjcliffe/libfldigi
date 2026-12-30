# libfldigi

A cross-platform plain-C library port of the digital-mode modems from
[FLDigi](http://www.w1hkj.com/) (soundcard modem suite by Dave Freese
W1HKJ and contributors). Unofficial port: the goal is to keep
behavior true to the original authors' intent while making the
modems easy to embed in new radio projects, including
resource-constrained and non-desktop targets.

## Status

### DSP foundation

`complex`, `fft`, `window`, and `resample` are in place.

### Modes

No modes ported yet. Planned: CW, RTTY (with the shared FSK
base), PSK (BPSK/QPSK/8PSK with FEC and multi-carrier
variants), MFSK with Contestia, Olivia, DominoEX, Thor,
Throb, Feldhell, IFKP, MT63, Wefax, Navtex with SITOR-B,
FSQ, DTMF decoding, and the RSID mode identifier. Each
mode section below names its modules as it lands.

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
