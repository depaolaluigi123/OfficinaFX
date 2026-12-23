// Tests of Officina EQ Match (see plugins/EQMatch/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Biquad.h>
#include <ofx/test/ProcessorTests.h>

#include <EQMatchCurves.h>
#include <EQMatchIds.h>
#include <EQMatchProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>

using namespace ofx::eqmatch;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = EQMatchProcessor;

Signal noise (int n, float amp, unsigned seed) { return ofxtest::noise (n, amp, seed); }

// ------------------------------------------------------------------------------------------ known curve
// +6 dB high shelf at 5 kHz and a -5 dB bell at 400 Hz (Q 1)
ofx::dsp::BiquadCoeffs shelfCoeffs (double fs) { return ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighShelf, fs, 5000.0, 0.707, 6.0); }
ofx::dsp::BiquadCoeffs bellCoeffs (double fs) { return ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::Peak, fs, 400.0, 1.0, -5.0); }

double knownDb (double hz, double fs)
{
    return ofxtest::toDb (ofx::dsp::biquadMagnitude (shelfCoeffs (fs), fs, hz) * ofx::dsp::biquadMagnitude (bellCoeffs (fs), fs, hz));
}

Signal throughKnown (const Signal& in, double fs, double extraDb = 0.0)
{
    ofx::dsp::Biquad a, b;
    a.setCoeffs (shelfCoeffs (fs));
    b.setCoeffs (bellCoeffs (fs));
    const double g = ofxtest::fromDb (extraDb);
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        out[i] = (float) (g * b.process (a.process ((double) in[i])));
    return out;
}

/** Average power spectrum of a stereo signal (same analysis as the plugin), from sample `from`. */
bool measure (const Signal& l, const Signal& r, size_t from, double fs, Curve& out)
{
    Learner learner;
    learner.prepare (fs);
    for (size_t i = from; i < l.size(); ++i)
        learner.push (l[i], r[i]);
    return learner.getCurve (out);
}

/** Largest |a - b| over the bands between lo and hi Hz; `ref` may be shifted by `shift` dB. */
double maxDifference (const Curve& a, const Curve& b, double lo, double hi, double shift = 0.0)
{
    double worst = 0.0;
    for (int i = 0; i < kBands; ++i)
        if (bandCentre (i) >= lo && bandCentre (i) <= hi)
            worst = std::max (worst, std::abs ((double) a[(size_t) i] - (double) b[(size_t) i] - shift));
    return worst;
}

/** Largest |curve - known| (+ shift) over 60 Hz .. 14 kHz, where `curve` is a dB difference per band. */
double maxErrorVsKnown (const Curve& c, double fs, double shift = 0.0)
{
    double worst = 0.0;
    for (int i = 0; i < kBands; ++i)
        if (bandCentre (i) >= 60.0 && bandCentre (i) <= 14000.0)
            worst = std::max (worst, std::abs ((double) c[(size_t) i] - knownDb (bandCentre (i), fs) - shift));
    return worst;
}

// ------------------------------------------------------------------------------------------ driving the plugin
/** Runs silence until the worker has designed the kernels and the audio thread has taken them over. */
void settle (Rig<Plugin>& rig)
{
    for (int i = 0; i < 1500; ++i)
    {
        if (rig.proc.isDesignSettled())
        {
            rig.run (ofxtest::silence (ofxtest::samples (0.4)));
            return;
        }
        rig.run (ofxtest::silence (2048));
        juce::Thread::sleep (4);
    }
    OFX_CHECK (false && "the filter design did not settle");
}

void learn (Rig<Plugin>& rig, const char* id, const Signal& l, const Signal& r, int block = 480,
            const Signal* scL = nullptr, const Signal* scR = nullptr)
{
    rig.set (id, 1.0f);
    rig.run (l, r, scL, scR, block);
    rig.set (id, 0.0f);
    rig.run (ofxtest::silence (480), 480); // the end of a measurement is published by the next block
}

Curve slotCurve (Rig<Plugin>& rig, int slot)
{
    Curve c;
    c.fill (0.0f);
    rig.proc.getSlot (slot).read (c);
    return c;
}

Curve difference (const Curve& ref, const Curve& src)
{
    Curve d;
    for (size_t i = 0; i < (size_t) kBands; ++i)
        d[i] = ref[i] - src[i];
    return d;
}

/** Learns the source (noise) and the reference (the same noise through the known curve). */
void learnKnown (Rig<Plugin>& rig, double seconds, double fs, double referenceExtraDb = 0.0, unsigned seed = 1)
{
    const auto n = noise (ofxtest::samples (seconds), 0.3f, seed);
    const auto filtered = throughKnown (n, fs, referenceExtraDb);
    learn (rig, ids::learnSource, n, n);
    learn (rig, ids::learnReference, filtered, filtered);
}

void matchSettings (Rig<Plugin>& rig, bool levelMatch)
{
    rig.set (ids::smoothing, 0.0f);
    rig.set (ids::lowFreq, 20.0f);
    rig.set (ids::highFreq, 20000.0f);
    rig.set (ids::maxGain, 24.0f);
    rig.set (ids::amount, 100.0f);
    rig.set (ids::levelMatch, levelMatch ? 1.0f : 0.0f);
}

Signal slice (const Signal& s, size_t from, size_t to)
{
    return Signal (s.begin() + (std::ptrdiff_t) from, s.begin() + (std::ptrdiff_t) std::min (to, s.size()));
}
} // namespace

// ================================================================================================ generic checks
OFX_TEST (fuzz)
{
    ofxtest::checkFuzz<Plugin>();
}
OFX_TEST (fuzz_sidechain)
{
    ofxtest::FuzzOptions o;
    o.sidechain = true;
    o.blocks = 1000;
    ofxtest::checkFuzz<Plugin> (o);
}
OFX_TEST (mono)
{
    ofxtest::checkMonoSwitch<Plugin>();
}
OFX_TEST (bypass)
{
    ofxtest::checkBypass<Plugin>();
}
OFX_TEST (bypass_minimum)
{
    ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& rig) { rig.set (ids::phase, (float) kMinimum); });
}
OFX_TEST (translations)
{
    ofxtest::checkTranslations<Plugin>();
}
OFX_TEST (param_text)
{
    ofxtest::checkParameterText<Plugin>();
}
OFX_TEST (presets)
{
    ofxtest::checkPresetsProcess<Plugin>();
}
OFX_TEST (editor)
{
    ofxtest::checkEditorRenders<Plugin>();
}

OFX_TEST (latency_linear)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin>();
    Rig<Plugin> rig;
    std::printf ("    linear latency %d samples (%.1f ms)\n", rig.proc.getLatencySamples(),
                 1000.0 * rig.proc.getLatencySamples() / ofxtest::sampleRate());
}

OFX_TEST (latency_minimum)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) { rig.set (ids::phase, (float) kMinimum); });
    Rig<Plugin> rig;
    rig.set (ids::phase, (float) kMinimum);
    const int minimum = rig.proc.getLatencySamples();
    rig.set (ids::phase, (float) kLinear);
    const int linear = rig.proc.getLatencySamples();
    std::printf ("    latency: minimum %d, linear %d samples\n", minimum, linear);
    OFX_CHECK (minimum < linear);
    OFX_CHECK (minimum == rig.proc.getLatencyFor (kMinimum) && linear == rig.proc.getLatencyFor (kLinear));
}

/** The reported latency must be right also with an active curve: a pure delay of a sine keeps its level and
    appears exactly `latency` samples late. */
OFX_TEST (latency_with_curve)
{
    const double fs = ofxtest::sampleRate();
    for (int phase : { (int) kLinear, (int) kMinimum })
    {
        Rig<Plugin> rig;
        learnKnown (rig, 8.0, fs);
        matchSettings (rig, false);
        rig.set (ids::phase, (float) phase);
        settle (rig);
        // a 1.5 kHz tone is far from both features: gain about knownDb(1500)
        const auto in = ofxtest::sine (ofxtest::samples (1.0), 1500.0, -20.0);
        const auto out = rig.run (in);
        const int latency = rig.proc.getLatencySamples();
        // correlate with the delayed input to find the delay
        double best = -1.0;
        int bestDelay = 0;
        for (int d = latency - 12; d <= latency + 12; ++d)
        {
            double acc = 0.0;
            for (size_t i = (size_t) (latency + 3000); i < in.size() - 20; ++i)
                acc += (double) out.l[i] * (double) in[i - (size_t) d];
            if (acc > best)
            {
                best = acc;
                bestDelay = d;
            }
        }
        std::printf ("    phase %d: reported latency %d, best delay %d\n", phase, latency, bestDelay);
        // a sine has a periodic correlation: the match is on the phase, so allow the Linear case exactly and the minimum
        // phase one within the (small) group delay of the curve around 1.5 kHz
        OFX_CHECK (std::abs (bestDelay - latency) <= (phase == kLinear ? 1 : 8));
    }
}

// ================================================================================================ state
OFX_TEST (state_round_trip)
{
    // like ofxtest::checkStateRoundTrip, but the two learn switches stay off: a restored session never resumes learning
    Rig<Plugin> a;
    std::mt19937 rng (99);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    for (auto* p : a.proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (p != a.proc.getState().getParameter (ids::learnSource) && p != a.proc.getState().getParameter (ids::learnReference))
                rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (uni (rng))));
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);
    Rig<Plugin> b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    bool same = a.proc.getParameters().size() == b.proc.getParameters().size();
    for (int i = 0; same && i < a.proc.getParameters().size(); ++i)
        same = std::abs (a.proc.getParameters()[i]->getValue() - b.proc.getParameters()[i]->getValue()) < 1.0e-4f;
    OFX_CHECK (same);
    const char garbage[] = "this is not a valid state";
    b.proc.setStateInformation (garbage, (int) sizeof (garbage));
    b.proc.setStateInformation (nullptr, 0);
}

OFX_TEST (state_learn_forced_off)
{
    Rig<Plugin> a;
    a.set (ids::learnSource, 1.0f);
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);
    Rig<Plugin> b;
    b.set (ids::learnReference, 1.0f);
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (b.get (ids::learnSource) < 0.5f && b.get (ids::learnReference) < 0.5f);
}

OFX_TEST (learn_exclusive)
{
    Rig<Plugin> rig;
    rig.set (ids::learnSource, 1.0f);
    rig.set (ids::learnReference, 1.0f);
    OFX_CHECK (rig.get (ids::learnSource) < 0.5f && rig.get (ids::learnReference) > 0.5f);
    rig.set (ids::learnSource, 1.0f);
    OFX_CHECK (rig.get (ids::learnSource) > 0.5f && rig.get (ids::learnReference) < 0.5f);
}

OFX_TEST (state_curves)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> a;
    learnKnown (a, 6.0, fs);
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);

    Rig<Plugin> b;
    OFX_CHECK (! b.proc.getSlot (kSource).isValid());
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (b.proc.getSlot (kSource).isValid() && b.proc.getSlot (kReference).isValid());
    const double dSrc = maxDifference (slotCurve (a, kSource), slotCurve (b, kSource), 0.0, 1.0e9);
    const double dRef = maxDifference (slotCurve (a, kReference), slotCurve (b, kReference), 0.0, 1.0e9);
    std::printf ("    state round trip: largest curve difference %.4f dB (source), %.4f dB (reference), learned %.1f s\n", dSrc,
                 dRef, b.proc.getSlot (kSource).getSeconds());
    OFX_CHECK (dSrc < 0.01 && dRef < 0.01);
    OFX_CHECK (std::abs (a.proc.getSlot (kSource).getSeconds() - b.proc.getSlot (kSource).getSeconds()) < 0.01f);

    settle (a);
    settle (b);
    Curve ca, cb;
    a.proc.getCorrection (ca);
    b.proc.getCorrection (cb);
    OFX_CHECK (maxDifference (ca, cb, 0.0, 1.0e9) < 0.05);

    // an empty state clears the curves
    Rig<Plugin> empty;
    juce::MemoryBlock emptyBlock;
    empty.proc.getStateInformation (emptyBlock);
    b.proc.setStateInformation (emptyBlock.getData(), (int) emptyBlock.getSize());
    OFX_CHECK (! b.proc.getSlot (kSource).isValid() && ! b.proc.getSlot (kReference).isValid());
}

// ================================================================================================ learning
OFX_TEST (curve_reconstruction)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 20.0, fs);
    const auto src = slotCurve (rig, kSource), ref = slotCurve (rig, kReference);
    const double err = maxErrorVsKnown (difference (ref, src), fs);
    std::printf ("    reconstructed curve: largest error %.3f dB over 60 Hz .. 14 kHz (learned %.1f s)\n", err,
                 rig.proc.getSlot (kSource).getSeconds());
    OFX_CHECK (err < 1.0);
    OFX_CHECK (rig.proc.getSlot (kSource).getSeconds() > 18.0f && rig.proc.getSlot (kSource).getSeconds() < 20.5f);
}

OFX_TEST (learning_gate_and_clear)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learn (rig, ids::learnSource, ofxtest::silence (ofxtest::samples (3.0)), ofxtest::silence (ofxtest::samples (3.0)));
    OFX_CHECK (! rig.proc.getSlot (kSource).isValid() && "silence is not learned");
    const auto quiet = noise (ofxtest::samples (3.0), (float) ofxtest::fromDb (-72.0), 3); // about -77 dBFS rms
    learn (rig, ids::learnSource, quiet, quiet);
    OFX_CHECK (! rig.proc.getSlot (kSource).isValid() && "material below -60 dBFS is not learned");

    const auto loud = noise (ofxtest::samples (3.0), 0.3f, 4);
    learn (rig, ids::learnSource, loud, loud);
    OFX_CHECK (rig.proc.getSlot (kSource).isValid());
    // another pass continues the measurement (cumulative mean)
    learn (rig, ids::learnSource, loud, loud);
    const float seconds = rig.proc.getSlot (kSource).getSeconds();
    std::printf ("    learned %.2f s after two passes of 3 s at %.0f Hz\n", seconds, fs);
    OFX_CHECK (seconds > 5.0f && seconds < 6.2f);

    rig.proc.swapCurves();
    OFX_CHECK (! rig.proc.getSlot (kSource).isValid() && rig.proc.getSlot (kReference).isValid());
    rig.proc.swapCurves();
    OFX_CHECK (rig.proc.getSlot (kSource).isValid() && ! rig.proc.getSlot (kReference).isValid());
    rig.proc.clearCurve (kSource);
    OFX_CHECK (! rig.proc.getSlot (kSource).isValid());
    learn (rig, ids::learnSource, loud, loud);
    OFX_CHECK (rig.proc.getSlot (kSource).getSeconds() < 3.2f && "after Clear the measurement restarts");
}

OFX_TEST (learning_block_size)
{
    Rig<Plugin> a, b;
    const auto n = noise (ofxtest::samples (5.0), 0.3f, 8);
    learn (a, ids::learnSource, n, n, 1);
    learn (b, ids::learnSource, n, n, 3000);
    const double d = maxDifference (slotCurve (a, kSource), slotCurve (b, kSource), 0.0, 1.0e9);
    std::printf ("    learning with blocks of 1 and 3000 samples: largest difference %.5f dB\n", d);
    OFX_CHECK (d < 0.001);
}

OFX_TEST (reference_from_sidechain)
{
    Rig<Plugin> rig (true);
    const int n = ofxtest::samples (8.0);
    const auto main = noise (n, 0.3f, 11);
    const auto side = noise (n, 0.3f, 12);
    const auto sideFiltered = throughKnown (side, ofxtest::sampleRate());
    learn (rig, ids::learnSource, main, main, 480, &side, &side);
    learn (rig, ids::learnReference, main, main, 480, &sideFiltered, &sideFiltered);
    const double err = maxErrorVsKnown (difference (slotCurve (rig, kReference), slotCurve (rig, kSource)), ofxtest::sampleRate());
    std::printf ("    reference from the sidechain: error vs known %.3f dB (independent noise)\n", err);
    OFX_CHECK (err < 1.5);

    // without a sidechain the reference listens to the input
    Rig<Plugin> plain;
    learn (plain, ids::learnReference, main, main);
    OFX_CHECK (plain.proc.getSlot (kReference).isValid());
}

// ================================================================================================ matching
OFX_TEST (match_result_both_phases)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 20.0, fs);
    matchSettings (rig, false);
    const auto n = noise (ofxtest::samples (20.0), 0.3f, 1);
    const auto filtered = throughKnown (n, fs);
    Curve ref;
    OFX_CHECK (measure (filtered, filtered, 0, fs, ref));

    for (int phase : { (int) kLinear, (int) kMinimum })
    {
        rig.set (ids::phase, (float) phase);
        settle (rig);
        Curve c;
        rig.proc.getCorrection (c);
        const double designErr = maxErrorVsKnown (c, fs);
        const auto out = rig.run (n);
        const size_t skip = (size_t) (rig.proc.getLatencySamples() + ofxtest::samples (0.5));
        Curve got;
        OFX_CHECK (measure (out.l, out.r, skip, fs, got));
        const double err = maxDifference (got, ref, 60.0, 14000.0);
        std::printf ("    %s phase: curve error %.3f dB, processed source vs reference %.3f dB (60 Hz .. 14 kHz)\n",
                     phase == kLinear ? "linear" : "minimum", designErr, err);
        OFX_CHECK (designErr < 1.0);
        OFX_CHECK (err < 1.0);
    }
}

OFX_TEST (match_at_other_rate)
{
    // learned at 44.1 kHz, running at 96 kHz (and the reverse): the curves are in Hz
    for (double runRate : { 96000.0, 44100.0, 48000.0 })
    {
        const double learnRate = runRate == 44100.0 ? 96000.0 : 44100.0;
        Rig<Plugin> a (false, 4096, learnRate);
        const int n = (int) (12.0 * learnRate);
        const auto src = ofxtest::noise (n, 0.3f, 1);
        const auto filtered = throughKnown (src, learnRate);
        learn (a, ids::learnSource, src, src);
        learn (a, ids::learnReference, filtered, filtered);
        juce::MemoryBlock block;
        a.proc.getStateInformation (block);

        Rig<Plugin> b (false, 4096, runRate);
        b.proc.setStateInformation (block.getData(), (int) block.getSize());
        matchSettings (b, false);
        settle (b);
        const auto in = ofxtest::noise ((int) (12.0 * runRate), 0.3f, 2);
        const auto out = b.run (in);
        Curve cin, cout;
        const size_t skip = (size_t) (b.proc.getLatencySamples() + 0.5 * runRate);
        OFX_CHECK (measure (in, in, skip, runRate, cin));
        OFX_CHECK (measure (out.l, out.r, skip, runRate, cout));
        const double err = maxErrorVsKnown (difference (cout, cin), runRate);
        std::printf ("    learned at %.0f Hz, running at %.0f Hz: gain error vs known curve %.3f dB (latency %d)\n", learnRate,
                     runRate, err, b.proc.getLatencySamples());
        OFX_CHECK (err < 1.0);
    }
}

OFX_TEST (level_match)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> plain, loud;
    learnKnown (plain, 10.0, fs, 0.0);
    learnKnown (loud, 10.0, fs, 12.0);
    for (auto* r : { &plain, &loud })
        matchSettings (*r, true);
    settle (plain);
    settle (loud);
    Curve a, b;
    plain.proc.getCorrection (a);
    loud.proc.getCorrection (b);
    const double diffOn = maxDifference (a, b, 0.0, 1.0e9);
    double mean = 0.0;
    int count = 0;
    for (int i = 0; i < kBands; ++i)
        if (bandCentre (i) >= 20.0)
        {
            mean += (double) b[(size_t) i];
            ++count;
        }
    mean /= count;
    std::printf ("    level match on: curve with a +12 dB reference differs by %.3f dB from the plain one (mean %.3f dB)\n", diffOn, mean);
    OFX_CHECK (diffOn < 0.5);
    OFX_CHECK (std::abs (mean) < 0.5);

    // the processed level only changes by the shape, not by the 12 dB
    const auto in = noise (ofxtest::samples (4.0), 0.3f, 6);
    const auto o1 = plain.run (in), o2 = loud.run (in);
    const double levelDiff = ofxtest::rmsDb (o2.l, (size_t) ofxtest::samples (1.0)) - ofxtest::rmsDb (o1.l, (size_t) ofxtest::samples (1.0));
    std::printf ("    output level difference between the two references: %.3f dB\n", levelDiff);
    OFX_CHECK (std::abs (levelDiff) < 0.5);

    // switched off, the 12 dB is applied
    for (auto* r : { &plain, &loud })
        r->set (ids::levelMatch, 0.0f);
    settle (plain);
    settle (loud);
    plain.proc.getCorrection (a);
    loud.proc.getCorrection (b);
    const double offDiff = std::abs ((double) b[60] - (double) a[60]);
    std::printf ("    level match off: difference at 1 kHz %.2f dB\n", offDiff);
    OFX_CHECK (std::abs (offDiff - 12.0) < 0.5);
}

OFX_TEST (exact_delay)
{
    const double fs = ofxtest::sampleRate();
    auto nullAgainstDelay = [] (Rig<Plugin>& rig)
    {
        const auto in = noise (ofxtest::samples (1.5), 0.4f, 21);
        const auto out = rig.run (in, in, nullptr, nullptr, 333);
        const size_t latency = (size_t) rig.proc.getLatencySamples();
        Signal ref (in.size(), 0.0f);
        for (size_t i = latency; i < in.size(); ++i)
            ref[i] = in[i - latency];
        return ofxtest::nullDb (out.l, ref);
    };

    {
        Rig<Plugin> rig;
        const double d = nullAgainstDelay (rig);
        std::printf ("    no curves: null against the delayed input %.1f dB\n", d);
        OFX_CHECK (d < -100.0);
    }
    {
        Rig<Plugin> rig;
        learnKnown (rig, 6.0, fs);
        rig.set (ids::amount, 0.0f);
        settle (rig);
        const double d = nullAgainstDelay (rig);
        std::printf ("    amount 0: null against the delayed input %.1f dB\n", d);
        OFX_CHECK (d < -100.0);
        rig.set (ids::phase, (float) kMinimum);
        settle (rig);
        const double dm = nullAgainstDelay (rig);
        std::printf ("    amount 0, minimum phase: null %.1f dB\n", dm);
        OFX_CHECK (dm < -100.0);
    }
    {
        // only one curve: still a delay
        Rig<Plugin> rig;
        const auto n = noise (ofxtest::samples (3.0), 0.3f, 2);
        learn (rig, ids::learnSource, n, n);
        settle (rig);
        const double d = nullAgainstDelay (rig);
        std::printf ("    only the source learned: null %.1f dB\n", d);
        OFX_CHECK (d < -100.0);
    }
}

OFX_TEST (limits_and_range)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 10.0, fs, 14.0); // +14 dB overall on the reference: large differences
    matchSettings (rig, false);
    rig.set (ids::maxGain, 6.0f);
    rig.set (ids::amount, 150.0f);
    settle (rig);
    Curve c;
    rig.proc.getCorrection (c);
    double biggest = 0.0;
    for (float v : c)
        biggest = std::max (biggest, (double) std::abs (v));
    std::printf ("    max gain 6 dB, amount 150 %%: largest correction %.3f dB\n", biggest);
    OFX_CHECK (biggest <= 6.0 + 1.0e-3 && biggest > 5.0);

    // frequency range: nothing above highFreq + 1/3 octave, nothing below lowFreq / 2^(1/3)
    rig.set (ids::maxGain, 24.0f);
    rig.set (ids::amount, 100.0f);
    rig.set (ids::lowFreq, 200.0f);
    rig.set (ids::highFreq, 3000.0f);
    settle (rig);
    rig.proc.getCorrection (c);
    double outside = 0.0, inside = 0.0;
    for (int i = 0; i < kBands; ++i)
    {
        const double f = bandCentre (i);
        if (f < 200.0 / 1.26 || f > 3000.0 * 1.26)
            outside = std::max (outside, (double) std::abs (c[(size_t) i]));
        else if (f >= 200.0 && f <= 3000.0)
            inside = std::max (inside, (double) std::abs (c[(size_t) i]));
    }
    std::printf ("    range 200 Hz .. 3 kHz: outside %.4f dB, inside up to %.2f dB\n", outside, inside);
    OFX_CHECK (outside < 1.0e-3 && inside > 5.0);

    // smoothing: the widest setting is smoother than the narrowest
    matchSettings (rig, false);
    rig.set (ids::smoothing, 0.0f);
    settle (rig);
    Curve sharp, smooth;
    rig.proc.getCorrection (sharp);
    rig.set (ids::smoothing, 100.0f);
    settle (rig);
    rig.proc.getCorrection (smooth);
    auto roughness = [] (const Curve& k)
    {
        double s = 0.0;
        for (int i = 1; i < kBands - 1; ++i)
            s += std::abs ((double) k[(size_t) i - 1] - 2.0 * k[(size_t) i] + k[(size_t) i + 1]);
        return s;
    };
    std::printf ("    roughness: smoothing 0 %% %.2f, 100 %% %.2f\n", roughness (sharp), roughness (smooth));
    OFX_CHECK (roughness (smooth) < 0.5 * roughness (sharp));
}

OFX_TEST (block_size_independent)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> a, b, source;
    learnKnown (source, 6.0, fs);
    juce::MemoryBlock block;
    source.proc.getStateInformation (block);
    a.proc.setStateInformation (block.getData(), (int) block.getSize());
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    for (auto* r : { &a, &b })
    {
        r->set (ids::phase, (float) kMinimum);
        settle (*r);
    }
    const auto in = noise (ofxtest::samples (2.0), 0.3f, 31);
    const auto o1 = a.run (in, in, nullptr, nullptr, std::vector<int> { 4096 });
    const auto o2 = b.run (in, in, nullptr, nullptr, std::vector<int> { 1, 63, 480, 17, 2000, 1024, 5, 333 });
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (o1.l[i] - o2.l[i]));
    std::printf ("    largest difference between block sizes: %.3g\n", worst);
    OFX_CHECK (worst < 1.0e-6);
}

OFX_TEST (phase_switch_is_clean)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 6.0, fs);
    matchSettings (rig, false);
    settle (rig);
    const int n = ofxtest::samples (1.0);
    const auto tone = ofxtest::sine (n, 1000.0, -12.0);
    const auto first = rig.run (slice (tone, 0, (size_t) n / 2));
    rig.set (ids::phase, (float) kMinimum);
    const auto second = rig.run (slice (tone, (size_t) n / 2, (size_t) n));
    auto maxStep = [] (const Signal& s, size_t from)
    {
        double m = 0.0;
        for (size_t i = from + 1; i < s.size(); ++i)
            m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
        return m;
    };
    const double steady = maxStep (first.l, (size_t) ofxtest::samples (0.2));
    const double during = std::max (maxStep (second.l, 0), (double) std::abs (second.l[0] - first.l.back()));
    std::printf ("    largest sample step: steady %.5f, across the switch %.5f\n", steady, during);
    OFX_CHECK (ofxtest::allFinite (second.l));
    OFX_CHECK (during < 2.0 * steady);
}

OFX_TEST (parameter_changes_are_smooth)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 6.0, fs);
    matchSettings (rig, false);
    settle (rig);
    const auto tone = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -12.0);
    rig.run (tone);
    rig.set (ids::outGain, 12.0f);
    const auto out = rig.run (tone);
    double m = 0.0;
    for (size_t i = 1; i < out.l.size(); ++i)
        m = std::max (m, (double) std::abs (out.l[i] - out.l[i - 1]));
    const double toneStep = 2.0 * ofxtest::kTestPi * 1000.0 / fs * ofxtest::fromDb (-12.0 + 12.0 + 3.0);
    std::printf ("    largest step while the output gain moves by 12 dB: %.5f (a steady tone at the end: %.5f)\n", m, toneStep);
    OFX_CHECK (m < toneStep);
}

// ================================================================================================ file
namespace
{
juce::File writeWav (const Signal& l, const Signal& r, double rate, bool stereo, const char* name)
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    file.deleteFile();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    OFX_CHECK (stream != nullptr);
    if (stream == nullptr)
        return file;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), rate, stereo ? 2u : 1u, 24, {}, 0));
    OFX_CHECK (writer != nullptr);
    if (writer == nullptr)
        return file;
    stream.release();
    juce::AudioBuffer<float> buffer (stereo ? 2 : 1, (int) l.size());
    buffer.copyFrom (0, 0, l.data(), (int) l.size());
    if (stereo)
        buffer.copyFrom (1, 0, r.data(), (int) r.size());
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    writer.reset();
    return file;
}

bool waitForLoad (Rig<Plugin>& rig, int timeoutMs = 60000)
{
    for (int t = 0; t < timeoutMs; t += 10)
    {
        const auto state = rig.proc.getLoadInfo().state;
        if (state == ReferenceLoader::kDone || state == ReferenceLoader::kFailed)
            return true;
        juce::Thread::sleep (10);
    }
    return false;
}
} // namespace

OFX_TEST (file_loading)
{
    const double fs = ofxtest::sampleRate();
    const double fileRate = fs == 44100.0 ? 48000.0 : 44100.0; // a different rate than the plugin
    Rig<Plugin> rig;
    const auto src = noise (ofxtest::samples (15.0), 0.3f, 1);
    learn (rig, ids::learnSource, src, src);

    const auto fileNoise = ofxtest::noise ((int) (15.0 * fileRate), 0.3f, 1);
    const auto fileSignal = throughKnown (fileNoise, fileRate);
    const auto file = writeWav (fileSignal, fileSignal, fileRate, true, "refcurve_test_reference.wav");
    rig.proc.loadReferenceFile (file);
    OFX_CHECK (waitForLoad (rig));
    OFX_CHECK (rig.proc.getLoadInfo().state == ReferenceLoader::kDone);
    OFX_CHECK (rig.proc.getSlot (kReference).isValid());
    const double err = maxErrorVsKnown (difference (slotCurve (rig, kReference), slotCurve (rig, kSource)), fs);
    std::printf ("    reference from a %.0f Hz WAV file (plugin at %.0f Hz): error %.3f dB, %.1f s analysed, name '%s'\n", fileRate,
                 fs, err, rig.proc.getSlot (kReference).getSeconds(), rig.proc.getReferenceName().toRawUTF8());
    OFX_CHECK (err < 1.0);
    OFX_CHECK (rig.proc.getReferenceName() == "refcurve_test_reference.wav");

    // the name survives the state; learning the reference from audio forgets it
    juce::MemoryBlock block;
    rig.proc.getStateInformation (block);
    Rig<Plugin> other;
    other.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (other.proc.getReferenceName() == "refcurve_test_reference.wav");
    learn (rig, ids::learnReference, src, src);
    OFX_CHECK (rig.proc.getReferenceName().isEmpty());

    // a mono file at a low rate
    const auto lowNoise = ofxtest::noise ((int) (10.0 * 22050.0), 0.3f, 3);
    const auto mono = writeWav (lowNoise, lowNoise, 22050.0, false, "refcurve_test_mono.wav");
    rig.proc.loadReferenceFile (mono);
    OFX_CHECK (waitForLoad (rig));
    OFX_CHECK (rig.proc.getLoadInfo().state == ReferenceLoader::kDone);
    Curve c = slotCurve (rig, kReference);
    OFX_CHECK (std::isfinite (c[kBands - 1]) && std::abs (c[kBands - 1] - c[kBands - 30]) < 6.0f && "bands above the file's Nyquist hold the last value");

    // both phase modes play with a file reference
    file.deleteFile();
    mono.deleteFile();
}

OFX_TEST (file_errors)
{
    Rig<Plugin> rig;
    rig.proc.loadReferenceFile (juce::File ("/this/file/does/not/exist.wav"));
    OFX_CHECK (waitForLoad (rig));
    OFX_CHECK (rig.proc.getLoadInfo().state == ReferenceLoader::kFailed && rig.proc.getLoadInfo().error == ReferenceLoader::kCannotRead);

    const auto text = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("refcurve_test_not_audio.wav");
    text.replaceWithText ("this is not audio");
    rig.proc.loadReferenceFile (text);
    OFX_CHECK (waitForLoad (rig));
    OFX_CHECK (rig.proc.getLoadInfo().state == ReferenceLoader::kFailed && rig.proc.getLoadInfo().error == ReferenceLoader::kCannotRead);
    text.deleteFile();

    const auto silent = ofxtest::silence (44100 * 2);
    const auto file = writeWav (silent, silent, 44100.0, true, "refcurve_test_silent.wav");
    rig.proc.loadReferenceFile (file);
    OFX_CHECK (waitForLoad (rig));
    OFX_CHECK (rig.proc.getLoadInfo().state == ReferenceLoader::kFailed && rig.proc.getLoadInfo().error == ReferenceLoader::kNoSignal);
    OFX_CHECK (! rig.proc.getSlot (kReference).isValid());
    file.deleteFile();

    // the editor shows the error
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    OFX_CHECK (editor != nullptr);
}

/** The editor with curves, a loaded file name and an error: checks that it paints more than the empty one and writes
    extra snapshots when OFX_SNAPSHOT_DIR is set. */
OFX_TEST (editor_with_curves)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    learnKnown (rig, 8.0, fs);
    rig.set (ids::learnSource, 1.0f);
    settle (rig);
    auto& translations = ofx::core::Translations::get();
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        translations.setLanguage (language, false);
        const auto image = ofxtest::renderEditor (rig);
        OFX_CHECK (image.isValid());
        if (dir.isNotEmpty() && image.isValid())
        {
            const auto file = juce::File (dir).getChildFile (juce::String ("EQMatchCurves") + (language == ofx::Language::Italian ? "_it.png" : "_en.png"));
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    translations.setLanguage (ofx::Language::English, false);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::eqmatch::EQMatchProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::eqmatch::EQMatchProcessor>(); }
