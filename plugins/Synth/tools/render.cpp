// Renders every factory preset playing a short progression and a line, one WAV each, and prints its figures.
//   Synth_render <folder> [sample rate]
#include <SynthProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdio>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: Synth_render <folder> [rate]\n");
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File folder = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    folder.createDirectory();
    const double fs = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 48000.0;

    struct Note
    {
        double start, length;
        int key;
    };
    std::vector<Note> notes;
    const int chords[4][4] = { { 57, 60, 64, 69 }, { 53, 57, 60, 65 }, { 48, 55, 64, 67 }, { 55, 59, 62, 67 } };
    for (int c = 0; c < 4; ++c)
        for (int key : chords[c])
            notes.push_back ({ 2.0 * c, 1.8, key });
    const int line[] = { 69, 72, 76, 74, 72, 71, 67, 69 };
    for (int i = 0; i < 8; ++i)
        notes.push_back ({ 9.0 + 0.5 * i, i == 7 ? 1.5 : 0.45, line[i] });

    const int count = std::make_unique<ofx::synth::SynthProcessor>()->getPresets().getNumFactory();
    for (int preset = 0; preset < count; ++preset)
    {
        ofx::synth::SynthProcessor synth;
        synth.getPresets().loadPreset (preset);
        synth.prepareToPlay (fs, 512);
        const auto name = synth.getPresets().getCurrentName();
        const int shift = name == "Bass" ? -24 : 0;
        const int total = (int) (16.0 * fs);
        juce::AudioBuffer<float> all (2, total), block (2, 512);
        for (int done = 0; done < total; done += 512)
        {
            const int n = std::min (512, total - done);
            juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, n);
            view.clear();
            juce::MidiBuffer midi;
            for (const auto& note : notes)
            {
                const int on = (int) (note.start * fs), off = (int) ((note.start + note.length) * fs);
                if (on >= done && on < done + n)
                    midi.addEvent (juce::MidiMessage::noteOn (1, note.key + shift, (juce::uint8) 100), on - done);
                if (off >= done && off < done + n)
                    midi.addEvent (juce::MidiMessage::noteOff (1, note.key + shift), off - done);
            }
            synth.processBlock (view, midi);
            for (int c = 0; c < 2; ++c)
                all.copyFrom (c, done, view, c, 0, n);
        }
        double sum[2] = {}, dc[2] = {}, step = 0.0;
        int clipped = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < total; ++i)
            {
                const double x = all.getSample (c, i);
                sum[c] += x * x;
                dc[c] += x;
                clipped += std::abs (x) >= 0.999 ? 1 : 0;
                if (i > 0)
                    step = std::max (step, std::abs (x - all.getSample (c, i - 1)));
            }
        double tail = 0.0;
        for (int i = total - (int) (0.5 * fs); i < total; ++i)
            tail = std::max (tail, (double) std::abs (all.getSample (0, i)));
        const auto db = [] (double x) { return 20.0 * std::log10 (x + 1.0e-12); };
        std::printf ("%-9s peak %6.1f dBFS  rms %6.1f  L-R %5.1f dB  dc %.5f  max step %.3f  clipped %d  last 0.5 s %6.1f\n",
                     name.toRawUTF8(), db (all.getMagnitude (0, total)), db (std::sqrt ((sum[0] + sum[1]) / (2.0 * total))),
                     db (std::sqrt (sum[0] / total)) - db (std::sqrt (sum[1] / total)), std::abs (dc[0]) / total, step, clipped, db (tail));

        const auto file = folder.getChildFile ("synth_" + name.replaceCharacter (' ', '_').toLowerCase() + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        if (auto stream = file.createOutputStream())
            if (std::unique_ptr<juce::AudioFormatWriter> writer { wav.createWriterFor (stream.get(), fs, 2, 24, {}, 0) })
            {
                stream.release();
                writer->writeFromAudioSampleBuffer (all, 0, total);
            }
    }
    return 0;
}
