// Tests: Stft, PitchShifter (both modes), SpectrumAnalyser, Oversampler.
#include <ofx/dsp/Oversampler.h>
#include <ofx/dsp/PitchShifter.h>
#include <ofx/dsp/Spectrum.h>
#include <ofx/dsp/Stft.h>
#include <ofx/test/OfxTest.h>

using namespace ofx::dsp;
using namespace ofxtest;

namespace
{
/** Frequency of a steady tone from the number of rising zero crossings in the analysed part. */
double estimateFrequency (const Signal& s, size_t from, size_t to, double fs)
{
    int crossings = 0;
    size_t first = 0, last = 0;
    for (size_t i = from + 1; i < to; ++i)
        if (s[i - 1] < 0.0f && s[i] >= 0.0f)
        {
            if (crossings == 0)
                first = i;
            last = i;
            ++crossings;
        }
    return crossings < 2 ? 0.0 : fs * (crossings - 1) / (double) (last - first);
}
} // namespace

OFX_TEST (stft_without_modification_is_a_delay)
{
    for (int overlap : { 4, 8 })
    {
        Stft stft;
        stft.prepare (10, overlap);
        const auto in = noise (8000, 0.5f, 3);
        Signal out (in.size());
        for (size_t i = 0; i < in.size(); ++i)
            out[i] = stft.process (in[i], [] (Cpx*, int) {});
        const size_t latency = (size_t) stft.getLatencySamples();
        OFX_CHECK (latency == 1024);
        double err = 0.0;
        for (size_t i = latency + 1024; i < in.size(); ++i)
            err = std::max (err, (double) std::abs (out[i] - in[i - latency]));
        OFX_CHECK (err < 1.0e-5);
    }
}

OFX_TEST (stft_spectral_processing_callback)
{
    // zeroing every bin above bin 20 acts as a brick-wall low-pass
    Stft stft;
    stft.prepare (11, 4);
    const double fs = sampleRate();
    const double binHz = fs / 2048.0;
    const auto in = sine (16000, 100.0 * binHz, -6.0, fs); // bin 100
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        out[i] = stft.process (in[i], [] (Cpx* bins, int count)
                               {
                                   for (int k = 21; k < count; ++k)
                                       bins[k] = {};
                               });
    OFX_CHECK (peakDb (out, 8000, 16000) < -90.0);
}

OFX_TEST (pitch_shifter_shifts_a_tone)
{
    const double fs = sampleRate();
    struct Case { PitchShifter::Mode mode; double semitones; double ratio; };
    const Case cases[] = { { PitchShifter::Mode::Granular, 12.0, 2.0 },  { PitchShifter::Mode::Granular, -12.0, 0.5 },
                           { PitchShifter::Mode::Granular, 7.0, std::pow (2.0, 7.0 / 12.0) },
                           { PitchShifter::Mode::PhaseVocoder, 12.0, 2.0 }, { PitchShifter::Mode::PhaseVocoder, -12.0, 0.5 },
                           { PitchShifter::Mode::PhaseVocoder, 5.0, std::pow (2.0, 5.0 / 12.0) } };
    for (const auto& c : cases)
    {
        PitchShifter ps;
        ps.prepare (fs, c.mode);
        ps.setSemitones (c.semitones);
        const double f0 = 220.0;
        const auto in = sine (samples (1.5), f0, -6.0);
        Signal out (in.size());
        for (size_t i = 0; i < in.size(); ++i)
            out[i] = ps.process (in[i]);
        OFX_CHECK (isBounded (out, 4.0f));
        const double measured = estimateFrequency (out, in.size() / 2, in.size(), fs);
        OFX_CHECK_NEAR (measured / (f0 * c.ratio), 1.0, 0.02);
        OFX_CHECK (rmsDb (out, in.size() / 2, in.size()) > -20.0); // level survives
    }

    // zero shift: the phase vocoder reproduces the tone's frequency and level
    PitchShifter id;
    id.prepare (fs, PitchShifter::Mode::PhaseVocoder);
    const auto in = sine (samples (1.0), 500.0, -6.0);
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        out[i] = id.process (in[i]);
    OFX_CHECK_NEAR (estimateFrequency (out, in.size() / 2, in.size(), fs), 500.0, 5.0);
    OFX_CHECK_NEAR (peakDb (out, in.size() / 2, in.size()), -6.0, 1.0);
    OFX_CHECK (id.getLatencySamples() == 2048);
}

OFX_TEST (pitch_shifter_formant_mode_and_robustness)
{
    PitchShifter ps;
    ps.prepare (sampleRate(), PitchShifter::Mode::PhaseVocoder);
    ps.setFormantPreserve (true);
    // a harmonic signal (pulse train through noise) with random shifts must stay finite and bounded
    std::mt19937 rng (4);
    std::uniform_real_distribution<double> u (-24.0, 24.0);
    bool ok = true;
    for (int b = 0; b < 60 && ok; ++b)
    {
        ps.setSemitones (u (rng));
        const auto in = b % 3 == 0 ? noise (4096, 1.0f, (unsigned) b) : sine (4096, 100.0 + 50.0 * b, -3.0);
        for (float x : in)
            ok = ok && std::isfinite (ps.process (x));
    }
    OFX_CHECK (ok);

    PitchShifter g;
    g.prepare (sampleRate(), PitchShifter::Mode::Granular);
    bool ok2 = true;
    for (int b = 0; b < 60 && ok2; ++b)
    {
        g.setSemitones (u (rng));
        const auto in = noise (4096, 1.0f, (unsigned) b);
        for (float x : in)
        {
            const float y = g.process (x);
            ok2 = ok2 && std::isfinite (y) && std::abs (y) < 4.0f;
        }
    }
    OFX_CHECK (ok2);
    OFX_CHECK (g.getLatencySamples() > 100);
}

OFX_TEST (spectrum_analyser_measures_a_tone)
{
    const double fs = sampleRate();
    SpectrumAnalyser sa;
    sa.prepare (fs, 11);
    sa.setAveraging (0.0);
    const int bin = 93;
    const double f = sa.binToHz (bin);
    const auto in = sine (8192, f, -6.0, fs);
    for (size_t pos = 0; pos < in.size(); pos += 512)
        sa.push (in.data() + pos, 512);
    OFX_CHECK (sa.update());
    const auto& db = sa.getSpectrumDb();
    int peakBin = 0;
    for (int k = 0; k < sa.getNumBins(); ++k)
        if (db[(size_t) k] > db[(size_t) peakBin])
            peakBin = k;
    OFX_CHECK (peakBin == bin);
    OFX_CHECK_NEAR (db[(size_t) bin], -6.02, 0.3);
    OFX_CHECK (db[(size_t) (bin + 20)] < -80.0);
    OFX_CHECK (sa.getPeakHoldDb()[(size_t) bin] > -7.0);
    OFX_CHECK (! sa.update()); // nothing new

    // a producer that is much faster than the consumer drops samples instead of blocking
    SpectrumAnalyser slow;
    slow.prepare (fs, 9);
    const auto big = noise (100000, 0.1f, 1);
    slow.push (big.data(), (int) big.size());
    OFX_CHECK (slow.getDroppedSamples() > 0);
    slow.update();

    SpectrumAnalyser unprepared; // must be harmless
    unprepared.push (big.data(), 100);
    OFX_CHECK (! unprepared.update());
}

OFX_TEST (oversampler_latency_and_level)
{
    const double fs = sampleRate();
    for (int factor : { 1, 2, 4, 8 })
        for (auto filter : { Oversampler::Filter::PolyphaseIir, Oversampler::Filter::LinearPhaseFir })
        {
            Oversampler os;
            os.prepare (1, 512, factor, filter);
            OFX_CHECK (os.getFactor() == factor);
            OFX_CHECK ((factor == 1) == (os.getLatencySamples() == 0));

            const auto in = sine (8192, 1000.0, -6.0, fs);
            Signal out = in;
            for (size_t pos = 0; pos < in.size(); pos += 512)
            {
                float* ch[1] = { out.data() + pos };
                juce::dsp::AudioBlock<float> block (ch, 1, 512);
                auto up = os.upsample (block);
                OFX_CHECK ((int) up.getNumSamples() == 512 * factor);
                os.downsample (block);
            }
            OFX_CHECK_NEAR (peakDb (out, 4096, 8192), -6.02, 0.2);

            // an impulse comes out latency samples later
            Oversampler imp;
            imp.prepare (1, 512, factor, filter);
            Signal x = impulse (1024, 100, 1.0f), y = x;
            for (size_t pos = 0; pos < x.size(); pos += 512)
            {
                float* ch[1] = { y.data() + pos };
                juce::dsp::AudioBlock<float> block (ch, 1, 512);
                imp.upsample (block);
                imp.downsample (block);
            }
            const int measured = (int) peakPosition (y) - 100;
            OFX_CHECK (std::abs (measured - imp.getLatencySamples()) <= 1);
        }
}
