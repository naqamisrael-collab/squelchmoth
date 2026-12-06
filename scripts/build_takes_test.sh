#!/bin/bash
# Builds the TakeRank unit test (JUCE core + audio basics + dsp).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; J="$ROOT/tracktion_engine/modules/juce/modules"; OUT="${OUT:-/tmp/spectra_build}"
mkdir -p "$OUT"
printf '#pragma once\n#include <juce_core/juce_core.h>\n#include <juce_audio_basics/juce_audio_basics.h>\n#include <juce_dsp/juce_dsp.h>\n' > "$OUT/JuceHeader.h"
D="-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_STANDALONE_APPLICATION=1 -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0 -DNDEBUG=1 -DJUCE_MODULE_AVAILABLE_juce_audio_formats=1"
g++ -O2 -std=c++17 $D -I"$OUT" -I"$J" -I"$ROOT/Source" "${TAKES_TEST:-/tmp/claude-0/s/860794965820/scratchpad/takes_test.cpp}" "$OUT/ct.cpp" "$OUT"/juce_*.o -lpthread -ldl -o "$OUT/takes_test" >&2
