# Keeping in sync with upstream

How the port tracks FLDigi, what deliberately
differs, and how to re-verify after an upstream
change.

## Source trees

All modes port from the FLDigi v4.1.23 tree.
Every ported file credits the upstream authors
and names the upstream source file and release
it was ported from; that header is the
authoritative file inventory.

## Oracle method

Upstream modem sources compile in temporary
harnesses with application globals stubbed;
the oracle never enters the repository. The
harness renders transmit audio from text,
feeds captures through the upstream receiver,
and cross-checks both directions against the
port. Sims run unseeded so every byte
reproduces. Trimmed vectors ship as committed
`.inc` files beside the tests; the full
batteries regenerate them in temporary
directories.

Comparisons are bit-exact unless the test
names its tolerance:

- Spectral paths use measured tolerances
  where the port runs kissfft and the oracle
  runs its own transform.

## Deterministic rules

Where upstream reads uninitialized or stale
state, the port takes a fixed rule pinned by
the suite.

- RTTY squelch: upstream gates decoding on a
  waterfall power metric; the port takes an
  explicit open/closed gate, default open.
- RTTY AFC: upstream clamps to the waterfall
  view; the port clamps to an explicit window,
  default 0 to 3000 Hz.
- RTTY filter length follows the baud table
  breakpoints by value (at most 110 baud takes
  512, then 256, 128, 64), or an explicit
  even length.
- RTTY transmit normalization and the line
  counter are per-context; upstream keeps
  them process-global.
- RTTY stop bits accept 1, 1.5, or 2; baud
  accepts 20 up to half the sample rate.
- CW squelch: upstream gates key transitions
  on a waterfall power metric; the port takes
  an explicit open/closed gate, default open.
- CW key shape, first-character, word-space,
  and level state are per-context; upstream
  keeps them process-global.
- CW prosign bytes and morse table enables
  default to upstream.
- DominoEX squelch: upstream gates decoded
  characters on a signal metric; the port
  takes an explicit open/closed gate,
  default open.
- DominoEX runs each speed at its native
  rate only; upstream always resamples to
  it. The secondary idle text defaults to
  a fixed string; upstream appends its
  own version number.
- DominoEX slowcpu defaults to full
  decoding; upstream auto-detects it from
  CPU speed at first launch.
- DominoEX cold-start acquisition and the
  trailing tone-to-silence transition
  decode near-tie symbol decisions that
  float rounding flips, so receive vectors
  pin the middle output between them.
- DominoEX zero-initializes its symbol
  history; upstream reads fresh zero pages
  there in practice.
- DominoEX loopback windows anchor at
  the back: acquisition emits a short
  toolchain-dependent transient before
  the first stable character, so the
  collected output must end with the
  expected stable run preceded by at
  most a few transient bytes.
- MFSK squelch: upstream gates decoded
  characters on a signal metric; the port
  takes an explicit open/closed gate,
  default open, and keeps the metric only
  to gate the AFC loop against a
  configurable squelch value.
- MFSK runs each mode at its native
  rate only; upstream always resamples to
  it. MFSK11 and MFSK22 run at 11025 Hz.
- MFSK omits picture send and receive.
  Decoded text still switches to the
  timed picture skip and back, so text
  around picture traffic matches; the
  ENQ byte transmits as text instead of
  triggering a picture send.
- MFSK keeps its soft-decision noise
  counters per context; upstream keeps
  them in one process-wide table that is
  never reset.
- MFSK gray helpers keep upstream names
  and bodies although the names read
  swapped against convention.
- MFSK cold-start acquisition decodes
  near-tie symbol decisions on voting
  modes; vectors pin the resulting
  prefixes where the integer-quantized
  decoder reproduces them exactly.
- Olivia shares its Jalocha DSP core
  with Contestia through private
  `src/pj_core.[ch]`, which stay out of
  the install set; upstream shares
  `pj_mfsk.h` the same way.
- Olivia squelch: upstream derives the
  sync threshold from a slider value
  each receive call; the port takes an
  explicit open/closed gate, default
  open, with the slider mapped the same
  way when closed.
- Olivia transmit dither replicates the
  C library random bit stream per
  context, reseeded at each transmission
  start; upstream consumes the
  process-global generator.
- Olivia cold-start acquisition and
  tone-to-silence edges decode near-tie
  decisions that float rounding flips,
  so receive vectors pin the message
  middle with a length bound.
- Olivia sequence growth preserves
  buffered data; upstream discards it
  there. The preset headroom covers
  every feed the suite issues, so the
  paths coincide.
- Olivia reads 0.0 for the sync-noise
  cell past the last table row; upstream
  reads past the buffer end there. The
  suite never reaches it.
- Olivia leaves the demodulator
  equalizer off; upstream defaults it
  off and the modems never enable it.
- Olivia and Contestia preset the
  receiver twice per configuration,
  mirroring upstream init: restart runs
  with the modem default center, then
  the first receive call re-presets with
  the configured center. The first pass
  can clamp the sync margin and the
  second keeps it.
- Contestia follows the same
  deterministic rules as Olivia, with
  the Contestia scrambling code,
  six-bit character mapping, and a
  default sync threshold of 3.0 instead
  of an always-open gate.
- THOR gates decoded characters on the
  upstream signal metric with an
  explicit on/off switch and level,
  defaulting to ungated.
- THOR runs each speed at its native
  rate only; upstream always resamples
  to it. THOR 5, 11, and 22 run at
  11025 Hz. The secondary idle text
  defaults to the upstream fallback
  string, pinned to the upstream
  release.
- THOR slowcpu defaults to reduced
  paths, matching the upstream
  configuration default.
- THOR cold-start acquisition and the
  trailing tone-to-tone transition
  decode near-tie decisions that float
  rounding flips, so receive vectors
  pin message contents between them.
- THOR keeps the upstream integer
  division in the fractional-path
  mixer, reads the same fixed history
  slots in the hard-decision CWI test,
  and zero-initializes the transmit bit
  register whose high bits upstream
  never read.
- THOR runs the bandpass filter in
  double precision through its own
  radix-2 overlap-add convolver; the
  pad tail sits on a static-burst
  knife-edge that float rounding
  straddles, so the float shared
  core cannot hold it.
- FSQ gates decoded characters on the
  upstream signal metric with an
  explicit on/off switch and level,
  defaulting to ungated, and keeps the
  channel-gate open and close rules on
  header, line, and trailer detection.
- FSQ runs at 12000 Hz only; upstream
  always resamples to it. The bin
  smoothers run at length 4 and the
  dwell at 3 hits, matching the
  upstream configuration defaults; the
  tuning knobs are not modeled.
- FSQ starts the symbol tracker and
  peak memory dropped and clear where
  upstream leaves them uninitialized;
  decoded messages match.
- FSQ decodes the raw monitor stream
  with the upstream control-character
  rendering; directed-protocol actions,
  relay, and display markers stay out.
- DTMF decodes keys incrementally as
  upstream batches them: characters on
  rising edges, separators after four
  silent frames with keys pending, and
  batch resets after ten. Only delivery
  timing differs, never content.
- DTMF keeps the upstream third row
  tone of 852 Hz and the double gap
  after spaces; both read odd against
  the standard and the comments but
  match the code and the vectors.
- DTMF rejects tone lengths under 4 ms
  and rates outside 4000 to 192000 Hz;
  shorter windows undercut the 4 ms
  edge taper and read out of bounds
  upstream.
- Feldhell decodes grayscale pixel
  columns, the modem's only receive
  output, with the upstream column
  assembly, repeats, inversion, gain,
  and squelch rules.
- Feldhell tests compare pixels past a
  short warmup prefix within one gray
  level; the peak normalization
  amplifies the single-precision
  filter's warmup noise past exact
  matching on the first columns, and
  boundary pixels flip by one level.
- Feldhell starts the FSK phase memory
  and the envelope peak tracker
  dropped and clear where upstream
  leaves them uninitialized; decoded
  columns match past warmup.
- Feldhell runs the receive lowpass at
  the upstream computed bandwidths;
  the runtime bandwidth control stays
  out, as does the transmit monitor
  that replays sent audio through the
  receiver.
- NAVTEX runs at 11025 Hz only.
- NAVTEX runs the mark/space lowpass
  pair in double precision through its
  own radix-2 overlap-add convolver
  with the upstream rtty response; the
  multicorrelator timing loop walks on
  single-precision envelope noise, so
  the float shared core cannot hold it.
- NAVTEX message framing, header and
  trailer detection, the station
  catalog, logging, the message queue,
  the AFC loop, and the timeout flush
  stay out; the NNNN trailer has no
  signal-path effect upstream.
- NAVTEX keeps the transmit oscillator
  phase and the last-decoded-character
  memory per context; upstream keeps
  them process-global.
- NAVTEX short-message tails drop
  where the transmit bit grid runs
  ahead of the receive grid; vectors
  pin the resulting transcripts.
- MT63 squelch: upstream gates
  decoded characters on a waterfall
  power metric; the port takes an
  explicit open/closed gate with a
  level against the decoder signal
  estimate, default open.
- MT63 transmit dither replicates
  the C library random bit stream
  per context, never reseeded;
  upstream consumes the
  process-global generator.
- MT63 zero-initializes correlator,
  slice, pipe, and window state
  that upstream leaves
  uninitialized; decoded
  transcripts match.
- MT63 masks the data scan start
  into the FFT window; upstream
  reads past the buffer for 500 Hz
  modes centered high, confirmed
  with a sanitizer. Vectors pin
  defined centers, where the mask
  is the identity.
- MT63 leaves the transmit-side
  receive drain out; callers run
  the explicit flush, which drops
  the final block exactly as
  upstream does.

## Deliberate deviations

Value-transparent caches, knobs, and dead
arguments stay out. Module state becomes
explicit arguments or workspace state; the
caller provides buffers and the signal path
performs no allocation.

- The overlap-add convolver runs kissfft
  instead of Green FFT with matching
  composite scaling.
- Signal samples are float; oscillator and
  mixer phases and the shaper table build
  stay double, matching upstream where fixed
  float rounding would drift or truncate.
- RTTY has no TX offset; transmit follows
  the receive center exactly.
- CW has no TX offset; transmit follows
  the receive center exactly.
- DominoEX has no TX offset; transmit
  follows the receive center exactly, and
  edges carry no PTT ramp since the modem
  never raises one.
- MFSK has no TX offset; transmit
  follows the receive center exactly.
  Edge ramps follow the modem's own
  start/stop flags, which fire at fixed
  positions inside the framing rather
  than at its ends.
- Olivia has no TX offset; transmit
  follows the receive center exactly.
  Tones and bandwidth configure from
  the upstream grid; the core still
  clamps and quantizes defensively.
- Olivia transmit start performs the
  allocation-free equivalent of the
  upstream re-preset, reaching the same
  state.
- THOR has no TX offset; transmit
  follows the receive center exactly,
  and edges carry no PTT ramp since the
  modem never raises one.
- PSK has no TX offset; transmit
  follows the receive center exactly,
  and OFDM modes use the fixed upstream
  centers with the same clamp. Edge
  ramps follow the modem's own
  start/stop flags, which the postamble
  consumes mid-stream on some families.
- PSK zeroes the receive symbol pair
  that upstream leaves uninitialized;
  decoded messages match while
  cold-start garbage may differ.
- PSK runs the vestigial AFC servo
  only where upstream feeds it
  (multi-carrier vestigial modes); the
  pilot tone stays out.
- THROB has no TX offset; transmit
  follows the receive center exactly,
  and edges carry no PTT ramp since the
  modem never raises one. Decoded text
  past the message (zero-tail tones) is
  implementation-defined: the port
  converts the convolver input to
  float, which tips near-tie tone
  decisions, so vectors pin the exact
  prefix through the message plus
  count bounds.
- IFKP has no TX offset; transmit
  follows the receive center exactly,
  and edges carry no PTT ramp since the
  modem never raises one. The bin
  smoothers run at length 3 as upstream
  init sets them; the baud-sized
  restart path is not modeled. The
  symbol tracker, peak memory, and
  channel gate that upstream leaves
  uninitialized start dropped, clear,
  and closed. Edge signal sums clamp
  to the bin array; upstream reads
  past it. Image triggers decode as
  text; image reception stays out.
- FSQ transmits at the fixed upstream
  center of 1500 Hz while receive
  follows the configured center, and
  edges carry no PTT ramp since the
  modem never raises one. The header
  checksum uses the upstream CRC
  without its lookup table.
- DTMF sizes its edge taper to the
  configured rate; upstream overflows
  its fixed taper past 32000 Hz. The
  frame assembler is per-context;
  upstream keeps it process-global.
- MT63 has no TX offset; transmit
  follows the receive center
  exactly. The tune and silence
  senders, carrier mark, drift
  simulator, and scope taps stay
  out as dead, meter, or display
  code.

## Shared code

Message layers ride shared codecs rather than
forking; shared numeric helpers port per mode
as file-static copies.

- The Olivia/Contestia Jalocha core ports
  once as private `src/pj_core.[ch]`,
  shared by both modems and kept out of
  the install set; upstream shares
  `pj_mfsk.h` between them the same way.

## File-backed state

State upstream keeps in files resolves
against caller-provided lists with read-back
accessors. File persistence stays out.

## Transmit contracts

Message-to-tone coding reuses each mode's
committed tone encoder; tones render through
the shared painters. None recorded yet.

## Staying out

GUIs, rig control, CAT/PTT, TX timing, audio
input and output, logbooks, macros, waterfall
and scope display, networking, and file
outputs stay out, as do the measurement and
analysis modems and the voice keyer. WEFAX
stays out as an image-only mode whose
receiver couples to wall-clock timing and
a map viewer; packet stays out as dead
upstream code.

## Vendored third party

`external/` holds pristine third-party
sources with license and version pin.
