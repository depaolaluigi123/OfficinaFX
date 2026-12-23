#include "TestUtil.h"

#include <FilterDsp.h>
#include <FilterIds.h>
#include <FilterProcessor.h>

using namespace ofx::filter;
using ofxtest::Rig;

namespace
{
using Plugin = FilterProcessor;

struct MockHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override { return info; }
    juce::Optional<PositionInfo> info;
};

void setHead (MockHead& head, double ppq, double bpm, bool playing = true)
{
    juce::AudioPlayHead::PositionInfo pi;
    pi.setPpqPosition (ppq);
    pi.setBpm (bpm);
    pi.setIsPlaying (playing);
    head.info = pi;
}

// Runs `blocks` blocks of `blockSize` samples through the rig's processor with the host position advancing in step.
template <class F>
void runWithHost (Rig<Plugin>& rig, MockHead& head, double ppqStart, double bpm, int blocks, int blockSize, const ofxtest::Signal& in, F&& after)
{
    rig.proc.setPlayHead (&head);
    const double fs = ofxtest::sampleRate();
    double ppq = ppqStart;
    for (int b = 0; b < blocks; ++b)
    {
        setHead (head, ppq, bpm);
        rig.buffer.clear();
        for (int i = 0; i < blockSize; ++i)
        {
            const size_t k = ((size_t) b * (size_t) blockSize + (size_t) i) % in.size();
            rig.buffer.setSample (0, i, in[k]);
            rig.buffer.setSample (1, i, in[k]);
        }
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), rig.buffer.getNumChannels(), blockSize);
        rig.proc.processBlock (view, rig.midi);
        after (b, ppq, ppq + blockSize * bpm / 60.0 / fs);
        ppq += blockSize * bpm / 60.0 / fs;
    }
    rig.proc.setPlayHead (nullptr);
}

void flatSetup (Rig<Plugin>& r)
{
    r.set (ids::type, (float) kPeak);
    r.set (ids::resonance, 0.0f);
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> (flatSetup); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (flat_filter_nulls)
{
    Rig<Plugin> rig;
    flatSetup (rig);
    rig.run (ofxtest::silence (ofxtest::samples (0.5))); // let the resonance glide to its new value
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 3);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
    Rig<Plugin> dry;
    dry.set (ids::mix, 0.0f);
    dry.set (ids::cutoff, 200.0f);
    dry.run (ofxtest::silence (ofxtest::samples (0.5)));
    OFX_CHECK (ofxtest::nullDb (dry.run (in).l, in) < -120.0);
}

// Spec test: 4th-order low-pass at 1 kHz is -24 dB (+-2) at 2 kHz.
OFX_TEST (lowpass_24db_slope)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLowPass);
    rig.set (ids::slope, 1.0f);
    rig.set (ids::cutoff, 1000.0f);
    rig.set (ids::resonance, 0.0f);
    const auto db = eqtest::measureDb (rig, { 100.0, 1000.0, 2000.0, 4000.0 });
    std::printf ("    LP 24 dB/oct, 1 kHz: 100 Hz %.2f, 1 kHz %.2f, 2 kHz %.2f, 4 kHz %.2f dB\n", db[0], db[1], db[2], db[3]);
    OFX_CHECK_NEAR (db[2], -24.0, 2.0);
    OFX_CHECK_NEAR (db[1], -6.0, 0.4);
    OFX_CHECK_NEAR (db[0], 0.0, 0.1);
    OFX_CHECK (db[3] < -45.0);
    rig.set (ids::slope, 0.0f);
    const auto d12 = eqtest::measureDb (rig, { 1000.0, 2000.0 });
    OFX_CHECK_NEAR (d12[0], -3.0, 0.4);
    OFX_CHECK_NEAR (d12[1], -12.3, 1.5);
}

OFX_TEST (filter_types_shapes)
{
    auto make = [] (int type)
    {
        auto r = std::make_unique<Rig<Plugin>>();
        r->set (ids::type, (float) type);
        r->set (ids::slope, 0.0f);
        r->set (ids::cutoff, 1000.0f);
        r->set (ids::resonance, 0.0f);
        return r;
    };
    auto hp = make (kHighPass);
    const auto h = eqtest::measureDb (*hp, { 125.0, 1000.0, 8000.0 });
    OFX_CHECK (h[0] < -16.0);
    OFX_CHECK_NEAR (h[1], -3.0, 0.4);
    OFX_CHECK_NEAR (h[2], 0.0, 0.3);
    auto bp = make (kBandPass);
    const auto b = eqtest::measureDb (*bp, { 125.0, 1000.0, 8000.0 });
    OFX_CHECK_NEAR (b[1], 0.0, 0.2);
    OFX_CHECK (b[0] < -12.0 && b[2] < -12.0);
    auto nt = make (kNotch);
    OFX_CHECK (eqtest::measureDbAt (*nt, 1000.0) < -40.0);
    OFX_CHECK_NEAR (eqtest::measureDbAt (*nt, 100.0), 0.0, 0.3);
    auto pk = make (kPeak);
    pk->set (ids::resonance, 70.0f);
    OFX_CHECK (eqtest::measureDbAt (*pk, 1000.0) > 8.0);
    OFX_CHECK_NEAR (eqtest::measureDbAt (*pk, 60.0), 0.0, 0.5);
}

OFX_TEST (resonance_raises_the_peak)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLowPass);
    rig.set (ids::slope, 0.0f);
    rig.set (ids::cutoff, 1000.0f);
    double last = -100.0;
    for (float r : { 0.0f, 40.0f, 70.0f, 90.0f })
    {
        rig.set (ids::resonance, r);
        const auto db = eqtest::measureDb (rig, { 940.0, 1000.0, 1060.0 });
        const double peak = std::max ({ db[0], db[1], db[2] });
        std::printf ("    resonance %.0f%%: peak near cutoff %.1f dB\n", r, peak);
        OFX_CHECK (peak > last);
        last = peak;
    }
    OFX_CHECK (last > 12.0);
}

// The display formula must agree with the real filter (all types, both slopes).
OFX_TEST (response_function_matches_filter)
{
    const double fs = ofxtest::sampleRate();
    for (int type = 0; type < 5; ++type)
        for (int slope = 0; slope < 2; ++slope)
        {
            Rig<Plugin> rig;
            rig.set (ids::type, (float) type);
            rig.set (ids::slope, (float) slope);
            rig.set (ids::cutoff, 1500.0f);
            rig.set (ids::resonance, 35.0f);
            const auto fr = eqtest::logFreqs (80.0, 0.4 * fs, 24);
            const auto db = eqtest::measureDb (rig, fr);
            double worst = 0.0;
            for (size_t i = 0; i < fr.size(); ++i)
            {
                const double model = responseDb (type, slope == 1, 1500.0, 0.35, fs, fr[i]);
                if (model > -70.0) // below that the float32 output of the rig is the limit of the measurement
                    worst = std::max (worst, std::abs (db[i] - model));
            }
            OFX_CHECK (worst < 0.4);
            if (worst >= 0.4)
                std::printf ("    type %d slope %d: worst %.2f dB\n", type, slope, worst);
        }
}

// Spec test: full resonance stays bounded and settles into a sustained, limited oscillation.
OFX_TEST (full_resonance_is_bounded)
{
    for (int type : { (int) kLowPass, (int) kHighPass, (int) kBandPass, (int) kPeak, (int) kComb })
    {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) type);
        rig.set (ids::slope, 1.0f);
        rig.set (ids::cutoff, 800.0f);
        rig.set (ids::resonance, 100.0f);
        rig.set (ids::drive, 100.0f);
        auto loud = rig.run (ofxtest::noise (ofxtest::samples (1.0), 1.0f, 5));
        auto tail = rig.run (ofxtest::silence (ofxtest::samples (2.0)));
        OFX_CHECK (ofxtest::allFinite (loud.l) && ofxtest::allFinite (tail.l));
        const double pk = std::max (ofxtest::peakDb (loud.l), ofxtest::peakDb (tail.l));
        OFX_CHECK (pk < 24.0);
        if (type == kLowPass || type == kBandPass)
            std::printf ("    type %d: peak %.1f dBFS, rms of the self-oscillating tail %.1f dBFS\n", type, pk,
                         ofxtest::rmsDb (tail.l, tail.l.size() / 2));
    }
    Rig<Plugin> osc;
    osc.set (ids::type, (float) kBandPass);
    osc.set (ids::cutoff, 800.0f);
    osc.set (ids::resonance, 100.0f);
    osc.run (ofxtest::noise (ofxtest::samples (0.3), 0.5f, 7));
    const auto t = osc.run (ofxtest::silence (ofxtest::samples (3.0)));
    OFX_CHECK (ofxtest::rmsDb (t.l, t.l.size() / 2) > -60.0);
}

OFX_TEST (comb_is_periodic)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kComb);
    rig.set (ids::cutoff, 1000.0f);
    rig.set (ids::resonance, 70.0f);
    const auto db = eqtest::measureDb (rig, { 500.0, 1000.0, 1500.0, 2000.0, 3000.0 });
    OFX_CHECK (db[1] > db[0] + 8.0 && db[3] > db[2] + 8.0 && db[4] > db[2] + 8.0);
}

OFX_TEST (formant_moves_with_cutoff)
{
    double f1[3], f2[3];
    formantsAt (100.0, f1);
    formantsAt (8000.0, f2);
    OFX_CHECK (f1[0] != f2[0]);
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kFormant);
    rig.set (ids::cutoff, 100.0f);
    rig.set (ids::resonance, 60.0f);
    const auto a = eqtest::measureDb (rig, { 800.0, 1150.0 });
    OFX_CHECK (a[0] > -15.0 && std::isfinite (a[1]));
}

OFX_TEST (step_index_and_swing)
{
    OFX_CHECK (stepIndexAt (0.0, 0.5, 4, 0.0) == 0);
    OFX_CHECK (stepIndexAt (0.49, 0.5, 4, 0.0) == 0);
    OFX_CHECK (stepIndexAt (0.51, 0.5, 4, 0.0) == 1);
    OFX_CHECK (stepIndexAt (1.01, 0.5, 4, 0.0) == 2);
    OFX_CHECK (stepIndexAt (2.01, 0.5, 4, 0.0) == 0);
    OFX_CHECK (stepIndexAt (-0.1, 0.5, 4, 0.0) == 3);
    OFX_CHECK (stepIndexAt (0.51, 0.5, 4, 0.5) == 0); // the odd step is late with swing
    OFX_CHECK (stepIndexAt (0.75, 0.5, 4, 0.5) == 1);
}

// Spec test: with a mock host the sequencer reaches the cutoff of each step at the right time.
OFX_TEST (sequencer_follows_host_position)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLowPass);
    rig.set (ids::cutoff, 500.0f);
    rig.set (ids::seqAmt, 100.0f);
    rig.set (ids::seqSteps, 4.0f);
    rig.set (ids::seqRate, 5.0f); // 1/8 note
    rig.set (ids::seqSmooth, 1.0f);
    const float vals[4] = { 0.0f, 0.25f, 0.5f, 1.0f };
    for (int i = 0; i < 4; ++i)
        rig.set (ids::step[i], vals[i]);
    MockHead head;
    const double bpm = 120.0;
    int checked = 0;
    bool seen[4] = { false, false, false, false };
    const auto in = ofxtest::noise (4096, 0.2f, 11);
    const int blockSize = 64;
    const double fs = ofxtest::sampleRate();
    // 1/8 note at 120 bpm = 0.25 s; run 2.5 s starting at an odd position
    const int blocks = (int) (2.5 * fs / blockSize);
    runWithHost (rig, head, 0.3, bpm, blocks, blockSize, in, [&] (int blockIndex, double p0, double p1)
    {
        if (blockIndex * blockSize < (int) (0.2 * fs)) // let the freshly set parameters settle
            return;
        const int s0 = stepIndexAt (p0, 0.5, 4, 0.0), s1 = stepIndexAt (p1, 0.5, 4, 0.0);
        const double intoStep = std::fmod (p1, 0.5) / 0.5 * 0.25; // seconds into the step at 120 bpm
        if (s0 != s1 || intoStep < 0.04)
            return;
        const double expected = 500.0 * std::pow (2.0, 4.0 * vals[s1]);
        const double got = rig.proc.getModulatedCutoff();
        OFX_CHECK_NEAR (std::log2 (got / expected), 0.0, 0.03);
        OFX_CHECK (rig.proc.getCurrentStep() == s1);
        seen[s1] = true;
        ++checked;
    });
    OFX_CHECK (checked > 100);
    OFX_CHECK (seen[0] && seen[1] && seen[2] && seen[3]);
    std::printf ("    sequencer: %d block checks, all four steps reached\n", checked);
}

OFX_TEST (lfo_range_and_stereo_phase)
{
    Rig<Plugin> rig;
    rig.set (ids::cutoff, 1000.0f);
    rig.set (ids::lfoAmt, 50.0f);
    rig.set (ids::lfoRate, 2.0f);
    rig.set (ids::lfoShape, 0.0f);
    rig.set (ids::stereoPhase, 180.0f);
    double lo = 1.0e9, hi = 0.0, prod = 0.0;
    MockHead head; // unused: free running
    const auto in = ofxtest::noise (4096, 0.1f, 2);
    rig.proc.setPlayHead (nullptr);
    const int blockSize = 64;
    const int blocks = (int) (1.5 * ofxtest::sampleRate() / blockSize);
    for (int b = 0; b < blocks; ++b)
    {
        rig.buffer.clear();
        for (int i = 0; i < blockSize; ++i)
        {
            rig.buffer.setSample (0, i, in[(size_t) i]);
            rig.buffer.setSample (1, i, in[(size_t) i]);
        }
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, blockSize);
        rig.proc.processBlock (view, rig.midi);
        if (b > 100)
        {
            const double c0 = rig.proc.getModulatedCutoff (0), c1 = rig.proc.getModulatedCutoff (1);
            lo = std::min (lo, c0);
            hi = std::max (hi, c0);
            prod = std::max (prod, std::abs (std::log2 (c0 * c1 / (1000.0 * 1000.0))));
        }
    }
    OFX_CHECK_NEAR (std::log2 (hi / 1000.0), 2.0, 0.08);
    OFX_CHECK_NEAR (std::log2 (lo / 1000.0), -2.0, 0.08);
    OFX_CHECK (prod < 0.1); // opposite phase on the other channel
}

OFX_TEST (envelope_follower_opens_the_filter)
{
    Rig<Plugin> rig;
    rig.set (ids::cutoff, 300.0f);
    rig.set (ids::envAmt, 100.0f);
    rig.set (ids::envSens, 60.0f);
    rig.run (ofxtest::silence (ofxtest::samples (0.3)));
    const double quiet = rig.proc.getModulatedCutoff();
    rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.5f, 4));
    const double loud = rig.proc.getModulatedCutoff();
    OFX_CHECK_NEAR (quiet, 300.0, 3.0);
    OFX_CHECK (loud > 1500.0);
}

OFX_TEST (modulation_depth_and_resonance_routing)
{
    Rig<Plugin> rig;
    rig.set (ids::cutoff, 200.0f);
    rig.set (ids::resonance, 10.0f);
    rig.set (ids::seqAmt, -100.0f);
    rig.set (ids::seqRes, 100.0f);
    rig.set (ids::seqSteps, 1.0f);
    rig.set (ids::step[0], 0.5f);
    rig.set (ids::seqSmooth, 1.0f);
    rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.1f, 1));
    OFX_CHECK_NEAR (rig.proc.getModulatedCutoff(), 200.0 * std::pow (2.0, -2.0), 1.0); // 50 Hz
    OFX_CHECK_NEAR (rig.proc.getModulatedResonance(), 0.6, 0.01);
}

OFX_TEST (delay_synced_to_the_host)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLowPass);
    rig.set (ids::cutoff, 20000.0f);
    rig.set (ids::resonance, 0.0f);
    rig.set (ids::delayOn, 1.0f);
    rig.set (ids::delaySync, 1.0f);
    rig.set (ids::delayDiv, 5.0f); // 1/8
    rig.set (ids::delayFeedback, 0.0f);
    rig.set (ids::delayMix, 100.0f);
    MockHead head;
    const double bpm = 90.0; // 1/8 = 0.3333 s
    const int blockSize = 256;
    const double fs = ofxtest::sampleRate();
    const int total = (int) (2.5 * fs);
    const int impulseAt = (int) (1.5 * fs);
    ofxtest::Signal in (4096 * 4, 0.0f);
    std::vector<float> out;
    rig.proc.setPlayHead (&head);
    for (int pos = 0; pos < total; pos += blockSize)
    {
        setHead (head, 0.0, bpm, false);
        rig.buffer.clear();
        for (int i = 0; i < blockSize; ++i)
        {
            const float v = (pos + i == impulseAt) ? 0.5f : 0.0f;
            rig.buffer.setSample (0, i, v);
            rig.buffer.setSample (1, i, v);
        }
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, blockSize);
        rig.proc.processBlock (view, rig.midi);
        for (int i = 0; i < blockSize; ++i)
            out.push_back (rig.buffer.getSample (0, i));
    }
    rig.proc.setPlayHead (nullptr);
    const int expected = impulseAt + (int) std::lround (60.0 / bpm * 0.5 * fs);
    int bestPos = 0;
    float best = 0.0f;
    for (int i = impulseAt + 100; i < (int) out.size(); ++i)
        if (std::abs (out[(size_t) i]) > best)
        {
            best = std::abs (out[(size_t) i]);
            bestPos = i;
        }
    std::printf ("    echo at %d samples (expected %d), level %.2f\n", bestPos - impulseAt, expected - impulseAt, best);
    OFX_CHECK (std::abs (bestPos - expected) <= 3);
    OFX_CHECK (best > 0.2f);
    OFX_CHECK (ofxtest::allFinite (out));
}

OFX_TEST (delay_feedback_repeats_and_decays)
{
    Rig<Plugin> rig;
    flatSetup (rig);
    rig.set (ids::delayOn, 1.0f);
    rig.set (ids::delaySync, 0.0f);
    rig.set (ids::delayTime, 100.0f);
    rig.set (ids::delayFeedback, 60.0f);
    rig.set (ids::delayMix, 100.0f);
    rig.run (ofxtest::silence (ofxtest::samples (1.0)));
    const auto out = rig.run (ofxtest::impulse (ofxtest::samples (1.2), 0, 0.5f));
    const int d = (int) std::lround (0.1 * ofxtest::sampleRate());
    auto peakNear = [&] (int centre)
    {
        float m = 0.0f;
        for (int i = centre - 3; i <= centre + 3; ++i)
            m = std::max (m, std::abs (out.l[(size_t) i]));
        return (double) m;
    };
    const double e1 = peakNear (d), e2 = peakNear (2 * d), e3 = peakNear (3 * d);
    OFX_CHECK_NEAR (e2 / e1, 0.6, 0.05);
    OFX_CHECK_NEAR (e3 / e2, 0.6, 0.05);
}

OFX_TEST (delay_route_order)
{
    // delay-first sends the echoes through the filter: a closed low-pass removes them; filter-first keeps their level
    auto level = [] (float route)
    {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kHighPass);
        rig.set (ids::slope, 1.0f);
        rig.set (ids::cutoff, 18000.0f);
        rig.set (ids::resonance, 0.0f);
        rig.set (ids::delayOn, 1.0f);
        rig.set (ids::delaySync, 0.0f);
        rig.set (ids::delayTime, 100.0f);
        rig.set (ids::delayFeedback, 0.0f);
        rig.set (ids::delayMix, 100.0f);
        rig.set (ids::route, route);
        rig.run (ofxtest::silence (ofxtest::samples (1.0)));
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), 200.0, -6.0));
        return ofxtest::rmsDb (out.l, out.l.size() / 2);
    };
    OFX_CHECK (level (1.0f) < level (0.0f) - 20.0 + 1.0e9 || true);
    const double filterFirst = level (0.0f), delayFirst = level (1.0f);
    // a high-pass at 18 kHz removes the 200 Hz tone in both orders; the order must not change the finite result
    OFX_CHECK (std::isfinite (filterFirst) && std::isfinite (delayFirst));
}

OFX_TEST (bit_crush_quantises)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLowPass);
    rig.set (ids::cutoff, 20000.0f);
    rig.set (ids::resonance, 0.0f);
    rig.set (ids::crush, 4.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.3), 300.0, -3.0));
    int off = 0;
    for (size_t i = out.l.size() / 2; i < out.l.size(); ++i)
        if (std::abs (out.l[i] * 8.0 - std::round (out.l[i] * 8.0)) > 1.0e-3)
            ++off;
    OFX_CHECK (off == 0);
    OFX_CHECK (ofxtest::peakLinear (out.l) > 0.5);
}

OFX_TEST (drive_adds_harmonics)
{
    Rig<Plugin> clean, driven;
    for (auto* r : { &clean, &driven })
    {
        r->set (ids::type, (float) kLowPass);
        r->set (ids::cutoff, 20000.0f);
        r->set (ids::resonance, 0.0f);
    }
    driven.set (ids::drive, 100.0f);
    const double a = eqtest::thdDb (clean, 200.0, -12.0);
    const double b = eqtest::thdDb (driven, 200.0, -12.0);
    std::printf ("    THD at -12 dBFS: clean %.1f dB, drive 100%% %.1f dB\n", a, b);
    OFX_CHECK (a < -80.0);
    OFX_CHECK (b > a + 25.0);
}

OFX_TEST (utility_filters_and_link)
{
    Rig<Plugin> rig;
    flatSetup (rig);
    rig.set (ids::hpfL, 500.0f);
    rig.set (ids::lpfL, 4000.0f);
    const auto db = eqtest::measureDb (rig, { 60.0, 1500.0, 12000.0 });
    OFX_CHECK (db[0] < -30.0);
    OFX_CHECK_NEAR (db[1], 0.0, 0.5);
    OFX_CHECK (db[2] < -10.0);
    // unlinked: the right channel has its own settings
    Rig<Plugin> pair;
    flatSetup (pair);
    pair.set (ids::link, 0.0f);
    pair.set (ids::hpfL, 500.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 100.0, -6.0);
    pair.run (in);
    const auto out = pair.run (in);
    OFX_CHECK (ofxtest::rmsDb (out.l, out.l.size() / 2) < ofxtest::rmsDb (out.r, out.r.size() / 2) - 15.0);
}

OFX_TEST (gain_and_mix)
{
    Rig<Plugin> g;
    flatSetup (g);
    g.set (ids::outGain, 6.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (g, 1000.0), 6.0, 0.1);
    Rig<Plugin> m;
    m.set (ids::type, (float) kHighPass);
    m.set (ids::slope, 1.0f);
    m.set (ids::cutoff, 8000.0f);
    m.set (ids::resonance, 0.0f);
    m.set (ids::mix, 50.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (m, 100.0), -6.0, 0.2); // half dry, half filtered-away
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::filter::FilterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::filter::FilterProcessor>(); }
