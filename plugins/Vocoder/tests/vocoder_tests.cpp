// Tests of Officina Vocoder. Thresholds come from the spec or from theory (stated per test), never from measurements.
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <VocoderIds.h>
#include <VocoderProcessor.h>

#include <cmath>
#include <vector>

using namespace ofx::vocoder;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = VocoderProcessor;
constexpr int kOrder = 16, kN = 1 << kOrder;

std::vector<double> powerSpectrum (const Signal& x, size_t from)
{
    ofx::dsp::Fft fft;
    fft.setOrder (kOrder);
    std::vector<ofx::dsp::Cpx> a ((size_t) kN);
    std::vector<double> w ((size_t) kN);
    ofx::dsp::makeHannWindow (w.data(), kN);
    for (int i = 0; i < kN; ++i)
        a[(size_t) i] = { (double) x[from + (size_t) i] * w[(size_t) i], 0.0 };
    fft.forward (a.data());
    std::vector<double> p ((size_t) kN / 2);
    for (size_t k = 0; k < p.size(); ++k)
        p[k] = a[k].re * a[k].re + a[k].im * a[k].im;
    return p;
}

void allFixedOff (Rig<Plugin>& rig)
{
    for (int k = 1; k <= kFixedVoices; ++k)
        rig.set (ids::voicePitch (k), 0.0f);
}

double bandOf (Rig<Plugin>& rig, int bands)
{
    int best = 0;
    for (int b = 1; b < bands; ++b)
        if (rig.proc.getBandLevelDb (b) > rig.proc.getBandLevelDb (best))
            best = b;
    return best;
}
} // namespace

// Spec: with the modulator silent the vocoder output is silent (< -80 dB), whatever the carrier does.
OFX_TEST (silent_modulator_gives_silence)
{
    Rig<Plugin> rig (true);
    rig.set (ids::noiseMix, 100.0f);
    rig.set (ids::scLevel, 100.0f);
    const auto sc = ofxtest::noise (ofxtest::samples (1.0), 0.5f, 3);
    const auto out = rig.run (ofxtest::silence (ofxtest::samples (1.0)), ofxtest::silence (ofxtest::samples (1.0)), &sc, &sc, 480);
    OFX_CHECK (ofxtest::peakDb (out.l) < -80.0 && ofxtest::peakDb (out.r) < -80.0);
}

// Spec: band energy tracks a modulator tone placed in band k.
// Theory (16 bands, 100 Hz..12 kHz => spacing 0.46 oct, each band = two cascaded 2nd-order band-pass filters of
// bandwidth = spacing): at the centre of band k the neighbours are ~ -14 dB and bands two or more away <= -25 dB.
// Required: band k is the maximum, >= 6 dB above its neighbours, >= 12 dB above every band 2+ away.
OFX_TEST (band_energy_tracks_modulator_tone)
{
    const int bands = 16;
    for (int k : { 3, 8, 12 })
    {
        Rig<Plugin> rig;
        rig.set (ids::bands, (float) bands);
        const double fc = Plugin::bandCentreHz (k, bands, ofxtest::sampleRate());
        rig.run (ofxtest::sine (ofxtest::samples (0.6), fc, -20.0));
        OFX_CHECK ((int) bandOf (rig, bands) == k);
        const float lk = rig.proc.getBandLevelDb (k);
        for (int b = 0; b < bands; ++b)
        {
            if (b == k)
                continue;
            const float margin = std::abs (b - k) == 1 ? 6.0f : 12.0f;
            OFX_CHECK (lk - rig.proc.getBandLevelDb (b) >= margin);
            if (lk - rig.proc.getBandLevelDb (b) < margin)
                std::printf ("    k=%d band %d: only %.1f dB below\n", k, b, lk - rig.proc.getBandLevelDb (b));
        }
    }
}

// The output spectrum follows the modulator: with a tone at the centre of band k, >= 80 % of the output energy lies within
// +-0.5 octave of it (theory above: band k ~ 91 % of the total envelope power).
OFX_TEST (output_energy_follows_modulator)
{
    const int bands = 16, k = 8;
    Rig<Plugin> rig;
    rig.set (ids::bands, (float) bands);
    const double fc = Plugin::bandCentreHz (k, bands, ofxtest::sampleRate());
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (3.0), fc, -20.0)).l;
    const auto p = powerSpectrum (out, (size_t) ofxtest::samples (1.0));
    const double binHz = ofxtest::sampleRate() / kN;
    double inBand = 0.0, total = 0.0;
    for (size_t i = 1; i < p.size(); ++i)
    {
        const double f = (double) i * binHz;
        total += p[i];
        if (f >= fc / std::sqrt (2.0) && f <= fc * std::sqrt (2.0))
            inBand += p[i];
    }
    OFX_CHECK (ofxtest::peakDb (out, (size_t) ofxtest::samples (1.0)) > -40.0);
    OFX_CHECK (inBand / total >= 0.8);
    if (inBand / total < 0.8)
        std::printf ("    in-band fraction %.3f\n", inBand / total);
}

// MIDI: no carrier at all -> silence; a held note makes sound; after release the output dies away again.
OFX_TEST (midi_notes_drive_the_carrier)
{
    Rig<Plugin> rig;
    allFixedOff (rig);
    rig.set (ids::noiseMix, 0.0f);
    const auto mod = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 9);
    const auto silent = rig.run (mod).l;
    OFX_CHECK (ofxtest::peakDb (silent) < -80.0);
    juce::MidiBuffer on, off;
    on.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0);
    off.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
    rig.proc.handleMidi (on);
    const auto sounding = rig.run (mod).l;
    OFX_CHECK (ofxtest::rmsDb (sounding, (size_t) ofxtest::samples (0.2)) > -50.0);
    rig.proc.handleMidi (off);
    rig.run (mod);
    const auto after = rig.run (mod).l;
    OFX_CHECK (ofxtest::peakDb (after) < -60.0);
}

// MIDI through processBlock: a note-on in the host MidiBuffer reaches the synth; a note-off silences it again.
OFX_TEST (midi_reaches_the_synth_through_processBlock)
{
    Rig<Plugin> rig;
    allFixedOff (rig);
    rig.set (ids::noiseMix, 0.0f);
    OFX_CHECK (rig.proc.acceptsMidi());
    const auto mod = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 9);
    rig.midi.clear();
    OFX_CHECK (ofxtest::peakDb (rig.run (mod).l) < -80.0);
    rig.midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0);
    OFX_CHECK (ofxtest::rmsDb (rig.run (mod).l, (size_t) ofxtest::samples (0.2)) > -50.0);
    rig.midi.clear();
    rig.midi.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
    rig.run (mod);
    rig.midi.clear();
    rig.run (mod);
    OFX_CHECK (ofxtest::peakDb (rig.run (mod).l) < -60.0);
}

// Sustain: a held note keeps the band levels. Release 100 ms: after 0.9 s of silence the unsustained level is
// e^-9 = -78 dB (> 30 dB below the burst); with sustain 100 % the hold decays with a 3 s time constant: e^-0.3 = -2.6 dB,
// so it must stay within 6 dB of the burst level.
OFX_TEST (sustain_holds_band_levels_while_a_note_is_held)
{
    auto run = [] (float sustain)
    {
        Rig<Plugin> rig;
        allFixedOff (rig);
        rig.set (ids::sustain, sustain);
        rig.set (ids::release, 100.0f);
        rig.set (ids::noiseMix, 0.0f);
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 52, 0.8f), 0);
        rig.proc.handleMidi (on);
        const auto burst = ofxtest::noise (ofxtest::samples (0.4), 0.3f, 4);
        const auto out = rig.run (ofxtest::concat ({ burst, ofxtest::silence (ofxtest::samples (0.9)) })).l;
        const auto n = out.size();
        const double early = ofxtest::rmsDb (out, (size_t) ofxtest::samples (0.2), (size_t) ofxtest::samples (0.4));
        const double late = ofxtest::rmsDb (out, n - (size_t) ofxtest::samples (0.1), n);
        return late - early;
    };
    OFX_CHECK (run (100.0f) > -6.0);
    OFX_CHECK (run (0.0f) < -30.0);
}

// Spread 0: mono carrier and no dry path -> identical channels; spread 100 %: bands are panned, channels differ.
OFX_TEST (spread_pans_the_bands)
{
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.3f, 8);
    {
        Rig<Plugin> rig;
        rig.set (ids::spread, 0.0f);
        const auto o = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (o.l, o.r) < -100.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::spread, 100.0f);
        const auto o = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (o.l, o.r) > -20.0);
    }
}

// Solo: soloing the carrier path gives exactly the carrier-only output.
OFX_TEST (solo_isolates_a_path)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 2);
    Rig<Plugin> a, b;
    a.set (ids::carrierMix, 100.0f);
    a.set (ids::vocoderMix, 0.0f);
    b.set (ids::carrierMix, 100.0f);
    b.set (ids::vocoderMix, 100.0f);
    b.set (ids::soloCar, 1.0f);
    const auto oa = a.run (in).l, ob = b.run (in).l;
    OFX_CHECK (ofxtest::peakDb (oa) > -40.0);
    OFX_CHECK (ofxtest::nullDb (oa, ob) < -100.0);
}

// Sidechain carrier: with the synth and noise off, only the sidechain input carries sound.
OFX_TEST (sidechain_is_a_carrier)
{
    const auto mod = ofxtest::noise (ofxtest::samples (0.6), 0.3f, 6);
    const auto sc = ofxtest::noise (ofxtest::samples (0.6), 0.3f, 7);
    const auto quiet = ofxtest::silence (ofxtest::samples (0.6));
    Rig<Plugin> rig (true);
    rig.set (ids::synthLevel, 0.0f);
    rig.set (ids::noiseMix, 0.0f);
    rig.set (ids::scLevel, 100.0f);
    const auto withSc = rig.run (mod, mod, &sc, &sc, 480).l;
    OFX_CHECK (ofxtest::rmsDb (withSc, (size_t) ofxtest::samples (0.2)) > -50.0);
    Rig<Plugin> rig2 (true);
    rig2.set (ids::synthLevel, 0.0f);
    rig2.set (ids::noiseMix, 0.0f);
    rig2.set (ids::scLevel, 100.0f);
    const auto without = rig2.run (mod, mod, &quiet, &quiet, 480).l;
    OFX_CHECK (ofxtest::peakDb (without) < -80.0);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (fuzz_with_sidechain)
{
    ofxtest::FuzzOptions o;
    o.sidechain = true;
    o.seed = 777;
    ofxtest::checkFuzz<Plugin> (o);
}
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::vocoder::VocoderProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::vocoder::VocoderProcessor>(); }
