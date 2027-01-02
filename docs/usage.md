# Using libfldigi

C99 library for the FLDigi soundcard modes. Receivers take audio
and report text; transmitters take text and render audio.

## Build and link

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Link the `fldigi` library with its include dir; the
vendored DSP objects fold into the archive. It builds
static by default; pass `-DBUILD_SHARED_LIBS=ON` for a
shared library. Pass `-DFLDIGI_BUILD_TESTS=OFF` to skip
the tests and tools.

## Concepts

- Rate: each modem documents its native sample rate;
  `resample` converts other rates. Receivers take mono
  float samples; transmitters render mono float.
- Workspaces: stateful modules expose an opaque type with
  `alloc` and NULL-safe `free`. `alloc` returns NULL on
  failure; workspaces hold no globals and are not shared
  across threads.
- Buffers: the caller provides all buffers. Length
  constants live next to each entry point; the signal
  path performs no allocation.
- Reports: receivers write decoded text into a
  caller-provided buffer and report truncation
  instead of overflowing it.
- Failures: fallible calls return NULL or a negative
  value; `void` calls cannot fail. Headers document the
  contract per call.

## Receive

- RTTY: `fldi_rtty_rx_feed` takes mono float
  samples and writes decoded Baudot or ASCII
  text. Native rate is 8000 Hz; other rates
  run directly since the filters scale with
  the configured rate.
- CW: `fldi_cw_rx_feed` takes mono float
  samples and writes decoded Morse text.
  Native rate is 8000 Hz; other rates run
  directly since the filters scale with
  the configured rate.
- DominoEX: `fldi_dominoex_rx_feed` takes
  mono float samples at the speed's native
  rate and writes primary bytes plus a
  secondary stream to a second buffer.
- MFSK: `fldi_mfsk_rx_feed` takes mono
  float samples at the mode's native
  rate and writes decoded bytes. AFC
  drifts the receive center while
  decoding; reset or reconfigure to
  recenter.
- Olivia: `fldi_olivia_rx_feed` takes
  mono float samples at 8000 Hz and
  writes decoded bytes;
  `fldi_olivia_rx_flush` drains trailing
  decoder state as raw bytes with no
  idle filtering.
- Contestia: `fldi_contestia_rx_feed`
  and `fldi_contestia_rx_flush` behave
  like their Olivia counterparts at
  8000 Hz, with the Contestia character
  set and sync threshold.
- THOR: `fldi_thor_rx_feed` takes mono
  float samples at the speed's native
  rate and writes primary bytes plus a
  secondary stream to a second buffer.

The `tools/` decoders show the full flow per
mode, including WAV input. The WAV reader
itself ships with the tests, not the
library.

## Transmit

- RTTY: `fldi_rtty_tx_begin`, `tx_putc`,
  `tx_idle`, and `tx_end` render mono float
  audio at the modem rate, shaped by default
  with the transmit level applied. Scale
  float output to int16 for playback.
- CW: `fldi_cw_tx_begin`, `tx_putc`, and
  `tx_end` key a shaped sidetone at the
  modem rate with the transmit level
  applied. Scale float output to int16
  for playback.
- DominoEX: `fldi_dominoex_tx_begin`,
  `tx_putc`, `tx_idle`, and `tx_end` key
  constant-envelope tones at the native
  rate with the transmit level applied.
  `tx_idle` sends secondary text. Scale
  float output to int16 for playback.
- MFSK: `fldi_mfsk_tx_begin`, `tx_putc`,
  `tx_idle`, and `tx_end` key
  constant-envelope tones at the native
  rate with the transmit level applied.
  Scale float output to int16 for
  playback.
- Olivia: `fldi_olivia_tx_begin`,
  `tx_putc`, `tx_idle`, and `tx_end`
  render edge tones and MFSK symbols at
  8000 Hz with the transmit level
  applied. Scale float output to int16
  for playback.
- Contestia: `fldi_contestia_tx_begin`,
  `tx_putc`, `tx_idle`, and `tx_end`
  behave like their Olivia counterparts
  at 8000 Hz, ending with edge tones
  and no trailing silence.
- THOR: `fldi_thor_tx_begin`, `tx_putc`,
  `tx_idle`, and `tx_end` key
  constant-envelope tones at the native
  rate with the transmit level applied.
  `tx_idle` sends secondary text. Scale
  float output to int16 for playback.

## Foundation modules

- `fft`: real and complex transforms over kissfft.
- `fftfilt`: overlap-add FFT convolution filter.
- `resample`: rational sample-rate conversion.
- `window`: analysis window functions.
- `complex`: single-precision complex helpers.
- `version`: library version string.

## Stays out

Live capture, audio input and output, rig control,
transmit timing, file formats, and GUIs belong to
the application.
