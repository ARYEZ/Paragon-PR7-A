#include "guitar/PlayerGuide.h"

#include <cmath>

namespace guitar::guide
{
    bool startsGroup (const std::vector<renders::Take>& list, size_t index)
    {
        return index == 0 || list[index].fret != list[index - 1].fret || list[index].layer != list[index - 1].layer;
    }

    namespace
    {
        // A short click: a sine burst, 1 ms in, decaying over about 25 ms.
        void addClick (std::vector<float>& out, double rate, double atSeconds, double hz, float level)
        {
            const auto start = (int) std::lround (atSeconds * rate);
            const auto length = (int) std::lround (0.04 * rate);
            const auto attack = std::max (1, (int) std::lround (0.001 * rate));
            for (int i = 0; i < length; ++i)
            {
                const auto at = start + i;
                if (at < 0 || at >= (int) out.size())
                    continue;
                const auto t = (double) i / rate;
                const auto envelope = (i < attack ? (double) i / attack : 1.0) * std::exp (-t / 0.008);
                out[(size_t) at] += level * (float) (envelope * std::sin (juce::MathConstants<double>::twoPi * hz * t));
            }
        }

        juce::String dynamicName (Articulation a, int layer)
        {
            if (a == Articulation::mute)
                return "Degree " + juce::String (layer + 1) + (layer == 0 ? " (tightest)" : layer == 4 ? " (lightest)" : "");
            return layer == 0 ? "Soft" : layer == 1 ? "Medium" : "Hard";
        }
    }

    std::vector<float> clickTrack (Articulation a, int string, double rate)
    {
        const auto list = renders::takes (a, string);
        const auto hold = renders::spec (a).holdSeconds;
        std::vector<float> out ((size_t) std::lround ((renders::lengthSeconds (a, string) + 2.0) * rate), 0.0f);
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto note = list[i].noteSeconds;
            const auto change = startsGroup (list, i);
            for (int beat = countInBeats; beat >= 1; --beat)
                addClick (out, rate, note - beat * beatSeconds, change ? changeClickHz : countClickHz, change ? 0.5f : 0.35f);
            addClick (out, rate, note, noteClickHz, 0.6f);
            addClick (out, rate, note + hold, stopClickHz, 0.15f);
        }
        return out;
    }

    juce::String timeText (double seconds)
    {
        const auto minutes = (int) (seconds / 60.0);
        const auto rest = seconds - 60.0 * minutes;
        return juce::String (minutes) + ":" + juce::String (rest, 2).paddedLeft ('0', 5);
    }

    juce::String cueSheet (Articulation a, int string)
    {
        const auto list = renders::takes (a, string);
        juce::StringArray rows;
        rows.add ("\"" + renders::fileName (a, string) + "\"");
        rows.add (juce::String ("Note,Time (min:sec),Fret,") + (a == Articulation::mute ? "Degree" : "Dynamic") + ",Stroke,Repeat,New group");
        std::array<int, 2> repeat {};
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& t = list[i];
            if (startsGroup (list, i))
                repeat = {};
            const auto stroke = t.stroke == Stroke::down ? 0 : 1;
            rows.add (juce::String ((int) i + 1) + "," + timeText (t.noteSeconds) + "," + (t.fret == 0 ? juce::String ("0 (open)") : juce::String (t.fret))
                      + "," + dynamicName (a, t.layer) + "," + (stroke == 0 ? "Down" : "Up") + "," + juce::String (++repeat[(size_t) stroke])
                      + "," + (startsGroup (list, i) ? "NEW" : ""));
        }
        return rows.joinIntoString ("\r\n") + "\r\n";
    }

    juce::String guideFileName (Articulation a, int string) { return renders::fileName (a, string) + " - guide"; }
    juce::String cueSheetFileName (Articulation a, int string) { return renders::fileName (a, string) + " - cue sheet"; }
}
