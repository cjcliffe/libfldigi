# Using libfldigi

C99 library for the FLDigi soundcard modes. Receivers take audio
and report text; transmitters take text and render audio.

## Build and link

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Link the `fldigi` static library with its include dir;
the vendored DSP objects fold into the archive. Pass
`-DFLDIGI_BUILD_TESTS=OFF` to skip the tests and tools.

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
- Reports: receivers deliver decoded text through a
  caller callback with a context pointer.
- Failures: fallible calls return NULL or a negative
  value; `void` calls cannot fail. Headers document the
  contract per call.

## Receive

Per-mode receive entry points land with their modes;
each takes a capture and reports text through the
callback. The `tools/` decoders show the full flow per
mode, including WAV input and resampling. The WAV
reader itself ships with the tests, not the
library.

## Transmit

Per-mode transmit entry points take text and render
float audio at the modem rate. Scale float output to
int16 for playback.

## Foundation modules

- `fft`: real and complex transforms over kissfft.
- `resample`: rational sample-rate conversion.
- `window`: analysis window functions.
- `complex`: single-precision complex helpers.
- `version`: library version string.

## Stays out

Live capture, audio input and output, rig control,
transmit timing, file formats, and GUIs belong to
the application.
