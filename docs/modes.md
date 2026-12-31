# Modes

What each supported mode is, how it works, and where
it came from. History follows the project's own
account; technical details match the code.

## RTTY

Baudot radioteletype: 5-bit characters sent as
mark/space frequency-shift keying, by default 45
baud with 170 Hz shift and 1.5 stop bits. The
receiver mixes mark and space to baseband,
filters each through the shared overlap-add
convolver, and decides bits with an optimal
automatic-threshold circuit feeding a start /
data / stop framing machine. The transmitter
shapes symbols with a raised-cosine shaper by
default, or keys tones directly. Modules:
`fftfilt`, `rtty`. Upstream:
`src/cw_rtty/rtty.cxx`,
`src/filters/fftfilt.cxx`, FLDigi 4.1.23.

Stays out: the multichannel viewer, FSK and
WinKeyer and Navigator keying, flrig FSK,
synop weather decoding, video and text IDs,
pretone, pseudo-FSK, and the waterfall-derived
signal metric behind the squelch gate.

## CW

Morse telegraphy: dots and dashes key an
audio sidetone, by default 18 words per
minute at 1500 Hz with shaped edges. The
receiver mixes the sidetone to baseband,
filters it through the shared overlap-add
convolver, and keys an attack/decay detector
with adaptive thresholds feeding dot/dash
timing, speed tracking, and a morse table
lookup, optionally by nearest-neighbor row
match. The transmitter shapes each element
with a Hanning or Blackman edge. Modules:
`cw`. Upstream: `src/cw_rtty/cw.cxx`,
`src/cw_rtty/morse.cxx`, FLDigi 4.1.23.

Stays out: the signal viewer, hardware and
CAT keying lines, QSK audio, synop decoding,
video and CW IDs, and the waterfall-derived
signal metric behind the squelch gate.

## DominoEX

Incremental-frequency-keyed MFSK text mode in
speeds from Micro to 88 baud, each tone step
carrying a 4-bit nibble. The receiver mixes
to baseband, filters through the shared
overlap-add convolver, and resolves tones
with a sliding DFT over several fractional
paths, tracking symbol timing with a sync
filter and decoding nibbles through a
varicode table, with an optional convolutional
FEC layer. A secondary text stream rides
alongside the primary. The transmitter keys
shaped constant-envelope tones. Modules:
`dominoex`. Upstream: `src/dominoex/`,
`src/mfsk/mfskvaricode.cxx`,
`src/filters/filters.cxx`,
`src/filters/viterbi.cxx`,
`src/mfsk/interleave.cxx`, FLDigi 4.1.23.

Stays out: the signal viewer and sync scope,
the waterfall-derived signal metric behind
the squelch gate, and the transmit echo,
which repeats the caller's input.

## MFSK

Multi-tone FSK text modes from MFSK4 to
MFSK128 plus long-interleave 64L and
128L variants, each symbol carrying a
Gray-coded group of bits. The receiver
mixes to baseband, filters through a
Hilbert and bandpass FIR pair, and
resolves tones with a sliding DFT,
tracking symbol timing with a sync
filter and frequency with an AFC loop,
forming soft decisions with dynamic
CWI avoidance and decoding them through
a convolutional FEC layer with voting
decoders on odd-bit modes. A picture
header in the text stream switches the
receiver to a timed skip that ends in a
reset, matching the text the modem
emits around picture traffic. The
transmitter keys shaped constant-envelope
tones. Modules: `mfsk`. Upstream:
`src/mfsk/mfsk.cxx`,
`src/mfsk/mfskvaricode.cxx`,
`src/filters/filters.cxx`,
`src/filters/viterbi.cxx`,
`src/mfsk/interleave.cxx`, FLDigi 4.1.23.

Stays out: picture send and receive,
the signal viewer and sync scope, the
waterfall-derived signal metric behind
the squelch gate, and the transmit echo,
which repeats the caller's input.

## Olivia

MFSK text mode with Walsh-Hadamard
forward error correction, in tone and
bandwidth combinations from 4/125 to
64/2000. Each block carries a few
characters spread over dozens of
symbols. The receiver equalizes the
input spectrum, demodulates symbol
slices with paired FFTs, and decodes
every time and frequency alignment in
parallel, integrating signal and noise
to lock synchronization before
printing. The transmitter frames the
payload with edge tones. Modules:
`olivia`, `pj_core`. Upstream:
`src/olivia/olivia.cxx`,
`src/include/jalocha/pj_mfsk.h`
(Pawel Jalocha, SP9VRC), FLDigi 4.1.23.

Stays out: the transmit monitor and
echo, the waterfall-derived signal
metric, the sync scope and frequency
display, and the 16-bit output
helpers, which serve display code.

## Contestia

MFSK text mode sharing Olivia's
modem core with a shorter block,
uppercase-only character set, and its
own scrambling code, in tone and
bandwidth combinations from 4/125 to
64/2000. The receiver gates decoded
blocks on a sync threshold instead of
printing everything. The transmitter
frames the payload with edge tones
and no trailing silence. Modules:
`contestia`, `pj_core`. Upstream:
`src/contestia/contestia.cxx`,
`src/include/jalocha/pj_mfsk.h`,
FLDigi 4.1.23.

Stays out: the transmit monitor and
echo, the waterfall-derived signal
metric, the sync scope and frequency
display, the 16-bit output helpers,
and the lowercase receive transform,
which callers apply themselves.

## THOR

Incremental-frequency-keyed MFSK text
mode in speeds from Micro to 100 baud,
each tone step carrying a 4-bit nibble
through a convolutional FEC layer with
interleaving and Viterbi decoding. The
receiver mixes to baseband, filters
through the shared overlap-add
convolver, and resolves tones with a
sliding DFT over several fractional
paths, tracking symbol timing with a
sync filter and decoding through soft
or hard symbol and bit paths. A
secondary text stream rides alongside
the primary. The transmitter keys
shaped constant-envelope tones.
Modules: `thor`. Upstream:
`src/thor/thor.cxx`,
`src/thor/thorvaricode.cxx`,
`src/filters/viterbi.cxx`,
`src/mfsk/interleave.cxx`, FLDigi 4.1.23.

Stays out: image send and receive, the
transmit monitor and echo, the sync
scope and frequency display, and the
mail-server signal reports, which serve
other layers.

## PSK

Phase-shift-keyed text modes: BPSK,
QPSK, 8PSK, PSKR, multi-carrier PSKR,
and OFDM. Single-carrier modes run one
differential detector; FEC families add
convolutional coding with interleaving
and dual Viterbi decoders voted by
metric. Multi-carrier modes spread one
coded stream over up to 32 carriers;
OFDM modes add a vestigial sliding-DFT
frequency servo. The receiver mixes
per-carrier NCOs through raised-cosine
or sinc filters, tracks symbol timing
with an early-late loop, and gates
output on a data-carrier detector with
squelch. Modules: `psk`. Upstream:
`src/psk/psk.cxx`,
`src/psk/pskcoeff.cxx`,
`src/psk/pskvaricode.cxx`,
`src/mfsk/mfskvaricode.cxx`,
`src/filters/filters.cxx`,
`src/filters/viterbi.cxx`,
`src/mfsk/interleave.cxx`, FLDigi 4.1.23.

Stays out: the multi-channel viewer,
the mail-server search and reports, the
pilot tone, signal-quality meters and
scopes, the IMD test signal, and the
unused 16PSK paths, which serve other
layers or no mode.

## THROB

Tone-pair text modes at one, two, and
four baud, in THROB and THROBX tone
sets. Each symbol keys two shaped
tones; THROB reaches shifted symbols
through a shift pair while THROBX
alternates idle and space symbols. The
receiver mixes to baseband through a
Hilbert filter, lowpasses through the
shared overlap-add convolver, and
correlates downsampled symbols against
tone prototypes, tracking symbol timing
with a pulse-matched sync filter and
gating output on a signal metric with
squelch. Modules: `throb`. Upstream:
`src/throb/throb.cxx`,
`src/filters/filters.cxx`,
`src/filters/fftfilt.cxx`, FLDigi 4.1.23.

Stays out: the sync scope and signal
display, which serve other layers.

## IFKP

Keyboard-chat MFSK at three baud
rates. Each symbol keys one of 33
tones spaced three FFT bins apart;
tone differences map through a table
to nibbles, and one or two nibbles
carry each character. The receiver
bandpasses the audio, runs windowed
block FFTs, smooths each bin through
a moving average, and accepts a tone
after a dwell, gating output on a
signal metric with squelch. Modules:
`ifkp`. Upstream: `src/ifkp/ifkp.cxx`,
`src/ifkp/ifkp_varicode.cxx`,
`src/filters/filters.cxx`, FLDigi 4.1.23.

Stays out: image and avatar send and
receive, the heard and audit logs,
and the callsign watch, which serve
other layers.

## FSQ

Directed chat MFSK at five baud
rates. Each symbol keys one of 33
tones spaced three FFT bins apart;
tone differences map through a table
to nibbles, and one or two nibbles
carry each character. Transmissions
open with a callsign header and close
with a trailer; the directed framing
appends a callsign checksum. The
receiver runs windowed block FFTs,
smooths each bin through a moving
average, and accepts a tone after a
dwell, gating output on a signal
metric with squelch. Transmit is
fixed at 1500 Hz while receive
follows the configured center.
Modules: `fsq`. Upstream:
`src/fsq/fsq.cxx`,
`src/fsq/fsq_varicode.cxx`,
`src/filters/filters.cxx`, FLDigi 4.1.23.

Stays out: image send and receive,
the FSQCAL and sounder exchanges,
message relay and directed-protocol
actions, the heard and audit logs,
and delayed transmit, which serve
other layers.

## DTMF

Dual-tone keypad signaling. Each
key sends a row tone plus a column
tone with shaped edges, followed by
a gap; spaces send a double gap.
The receiver runs Goertzel filters
per frame, accepts the strongest
row and column pair above a floor,
and debounces keys across frames
with silence gaps between batches.
Modules: `dtmf`. Upstream:
`src/dtmf/dtmf.cxx`,
`src/filters/filters.cxx`, FLDigi 4.1.23.

Stays out: the dial-string wait and
length modifiers, which parse caller
configuration, and the key display,
which serves another layer.

## Feldhell

Hellschreiber facsimile text in
seven speed variants. Characters
render through a raster font into
pixel columns keyed as on-off tones,
or as frequency shifts in the FSK
variants, with shaped keying edges.
The receiver demodulates columns of
grayscale pixels through a Hilbert
transform, mixer, and lowpass, with
automatic gain, peak normalization,
and squelch. Modules: `feld`.
Upstream: `src/feld/feld.cxx`,
`src/feld/feldfonts.cxx`,
`src/filters/filters.cxx`,
`src/filters/fftfilt.cxx`, FLDigi 4.1.23.

Stays out: the raster display and
marquee, which serve another layer;
decoded output is raw pixel columns.

## NAVTEX

Marine safety broadcast and SITOR-B
collective FEC telex: 100 baud
frequency-shift keying with 170 Hz
shift carrying CCIR-476 7-bit
characters, each repeated five
characters later for time diversity.
The receiver mixes mark and space to
baseband through a matched lowpass
pair, decides bits with an
automatic-threshold discriminator,
and tracks bit timing with an
early/prompt/late multicorrelator,
repairing failed characters from the
repeat copy, the averaged pair, or a
single-bit flip. Transmissions open
with a phasing carrier and a ZCZC
header and close with an NNNN
trailer. Modules: `navtex`. Upstream:
`src/navtex/navtex.cxx`,
`src/filters/fftfilt.cxx`, FLDigi
4.1.23.

Stays out: message framing and header
and trailer detection, the station
catalog and ADIF/KML logs, the
received-message queue, the AFC loop
and waterfall signal metric, and the
transmission-status display, which
serve other layers.

## MT63

Sixty-four-carrier differential BPSK
OFDM with Walsh-Hadamard forward
error correction and short or long
interleaving, in 500, 1000, and 2000
Hz bandwidths. Transmissions open
with a tuning tone pair. The
receiver splits and decimates the
audio, tracks symbol time and
frequency offset with integrated
correlators, demodulates data
slices against reference phases,
and decodes every carrier offset
in parallel, printing the best
signal-to-noise alignment. Modules:
`mt63`. Upstream: `src/mt63/mt63.cxx`,
`src/mt63/mt63base.cxx`, the MT63
subset of `src/mt63/dsp.cxx` (Pawel
Jalocha, SP9VRC), FLDigi 4.1.23.

Stays out: the signal viewer and
sync scope, the waterfall-derived
signal metric behind the squelch
gate, the transmit-side receive
drain, the tune and silence
senders, and the carrier-mark and
drift-simulator paths, which are
dead, meters, or serve other
layers.
