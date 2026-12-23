#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{ printf '#include <stdint.h>\n#define TABLESIZE 4096\n#define INDTCM\n'; sed '/^#include/d; s/INDTCM //g' Core/Src/Soundengine/DSPAudio/wavetable.c; } > "$tmp/waves.c"
cc -O2 -DQS_HOST_TEST -Itests/dual_stubs -ICore/Inc Core/Src/DualInstrument.c Core/Src/menu/QuadSynthUI.c Core/Src/Soundengine/QuadSynth.c "$tmp/waves.c" tests/dual_instrument_host.c -lm -o "$tmp/test"
"$tmp/test"
