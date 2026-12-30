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
the suite. None recorded yet.

## Deliberate deviations

Value-transparent caches, knobs, and dead
arguments stay out. Module state becomes
explicit arguments or workspace state; the
caller provides buffers and the signal path
performs no allocation.

## Shared code

Message layers ride shared codecs rather than
forking; shared numeric helpers port per mode
as file-static copies. None recorded yet.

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
analysis modems and the voice keyer.

## Vendored third party

`external/` holds pristine third-party
sources with license and version pin.
