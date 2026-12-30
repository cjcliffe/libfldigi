# Tools

Developer utilities, built with the tests:

- `wavinfo <file.wav>` — prints WAV format, level stats, and the
  strongest spectral peaks of the first second.
- `rttydecode <file.wav>` — decodes RTTY audio to text;
  `--baud`, `--shift`, `--bits`, `--parity`, `--stop`,
  `--center`, `--reverse`, `--no-afc` override the defaults.
- `cwdecode <file.wav>` — decodes CW audio to text; `--wpm`,
  `--center`, `--bw`, `--som`, `--no-track` override the
  defaults.
- `domexdecode <file.wav>` — decodes DominoEX audio to text;
  `--mode`, `--center`, `--bw`, `--fec`, `--slowcpu`,
  `--reverse`, `--no-filter` override the defaults, `--sec`
  prints the secondary stream. The file rate must be the
  speed's native rate.
- `mfskdecode <file.wav>` — decodes MFSK audio to text;
  `--mode`, `--center`, `--reverse`, `--no-afc` override
  the defaults. The file rate must be the mode's native
  rate.
- `oliviadecode <file.wav>` — decodes Olivia audio to
  text, flushing trailing state; `--tones`, `--bw`,
  `--center`, `--reverse`, `--smargin`, `--sinteg`,
  `--no-8bit` override the defaults. The file rate
  must be 8000 Hz.
- `contestiadecode <file.wav>` — decodes Contestia audio
  to text, flushing trailing state; same options as
  `oliviadecode`. The file rate must be 8000 Hz.
- `thordecode <file.wav>` — decodes THOR audio to text;
  `--mode`, `--center`, `--bw`, `--fastcpu`, `--reverse`,
  `--no-filter`, `--hard-symbols`, `--hard-bits`,
  `--no-preamble` override the defaults, `--sec` prints
  the secondary stream instead. The file rate must
  match the speed.

Per-mode `decode` utilities land beside their modes.
