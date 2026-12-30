// OfficinaFX - Audio to MIDI: the last take as a MIDI file. GPLv3.
#pragma once

#include "Take.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace ofx::a2m
{
struct ExportSettings
{
    double sampleRate = 48000.0;
    std::int64_t start = 0;       ///< time of the beginning of the take
    std::int64_t end = 0;         ///< now: notes still on end here
    double bpm = 120.0;
    double offsetQuarters = 0.0;  ///< place of the start of the take inside its bar
    int numerator = 4, denominator = 4;
    double gridQuarters = 0.0;    ///< 0 = no quantisation
    double strength = 1.0;        ///< 0..1
};

constexpr int kTicksPerQuarter = 960;

/** One track, format 0: tempo, time signature and the notes (and bends) of the take. Note starts are moved
    towards the grid, keeping the length of each note. */
juce::MidiFile makeMidiFile (const std::vector<TakeEvent>& events, const ExportSettings& s);
} // namespace ofx::a2m
