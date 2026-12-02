#pragma once

#include "guitar/RenderList.h"

// PLAYER GUIDES (PR7-I 0.7.9): what a guitarist plays a render list to, when the takes come from a real guitar instead
// of a sample library (the owner's guitarist records the sustain v2 and palm mute v2 lists). A list's MIDI file marks the
// moment each note must sound, with no warning; a player needs a count-in and to know what comes next. Our own design.
//
//   - THE CLICK (`clickTrack`): a beat every `beatSeconds` (0.4 s, 150 BPM). Before every note three count-in clicks,
//     the note on the fourth (accented, higher); the count-in clicks higher still when that note starts a new fret, a
//     new dynamic or a new degree of muting (`startsGroup`), so the change is heard coming; a soft low tick when the
//     note's time is up (stop the string). Palm-mute slots (1.6 s) are exactly four beats: a steady 150 BPM metronome.
//     It starts at the list's time zero, so it lines up with the MIDI file and the recording.
//   - THE CUE SHEET (`cueSheet`): one CSV row per note (opens in a spreadsheet, prints): its number, its time (as the DAW's
//     timeline shows it), the fret, the dynamic or degree, the stroke, which repeat, and whether a new group starts.
namespace guitar::guide
{
    inline constexpr double beatSeconds = 0.4;
    inline constexpr int countInBeats = 3;
    inline constexpr double sampleRate = 22050.0;   // clicks need no more; a 53 min palm-mute guide is ~140 MB as 16-bit WAV

    // Click pitches (Hz) and levels, for the tests.
    inline constexpr double countClickHz = 1000.0, changeClickHz = 2000.0, noteClickHz = 1500.0, stopClickHz = 600.0;

    bool startsGroup (const std::vector<renders::Take>& list, size_t index);
    std::vector<float> clickTrack (Articulation, int string, double rate = sampleRate);
    juce::String cueSheet (Articulation, int string);
    juce::String timeText (double seconds);   // "1:02.25"
    juce::String guideFileName (Articulation, int string);     // "<list name> - guide" (no extension)
    juce::String cueSheetFileName (Articulation, int string);  // "<list name> - cue sheet"
}
