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

Per-mode `decode` utilities land beside their modes.
