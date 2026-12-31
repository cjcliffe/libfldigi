# Tests

Each `test_<name>.c` builds a program that returns 0 on success and nonzero
on failure, registered with CTest in `CMakeLists.txt`. Run them with:

    ctest --test-dir build --output-on-failure

Decoder tests load reference audio committed as `.wav` files in
`vectors/` and compare decoder output against the expected
values stored alongside them. Per-mode `<mode>_meta.inc`
files carry the sample rates and unpadded transmit lengths
the tests need; small transcript tables stay as `.inc`
sources. The tests locate the vectors directory through the
`FLDIGI_VECTORS_DIR` compile definition.

Shared test support lives alongside the tests (`wav.c`, built as the
`wavutil` library).
