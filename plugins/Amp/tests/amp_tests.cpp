// Tests of Officina Amp (see plugins/Amp/SPEC.md). Run by CTest at 44.1 and 96 kHz. Measured values are printed.
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <AmpCabinet.h>
#include <AmpDsp.h>
#include <AmpIds.h>
#include <AmpIr.h>
#include <AmpProcessor.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>

using namespace ofx::amp;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = AmpProcessor;

const char* const kChannelNames[kNumChannels] = { "Clean", "Crunch", "Lead", "Bass" };
const char* const kCabNames[kNumCabinets] = { "Off", "Open 1x12", "Combo 2x10", "Closed 4x12", "Bass 4x10", "File" };

/** Test set-up: a channel, the cabinet and the quality; everything else keeps its default. */
void configure (Rig<Plugin>& rig, int channel, int cab = kCabOff, int quality = kQuality4x)
{
    rig.set (ids::channel, (float) channel);
    rig.set (ids::cabinet, (float) cab);
    rig.set (ids::quality, (float) quality);
}

size_t tailStart (const Signal& s, double seconds)
{
    return s.size() - (size_t) ofxtest::samples (seconds);
}

double rmsDbRange (const Signal& s, double fromSec, double toSec)
{
    return ofxtest::rmsDb (s, (size_t) ofxtest::samples (fromSec), (size_t) ofxtest::samples (toSec));
}

/** Amplitude of harmonic k of f0 in the last `cycles` cycles (coherent correlation). */
double harmonicAmp (const Signal& s, double f0, int k, int cycles)
{
    const double fs = ofxtest::sampleRate();
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = s.size() - len;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * k * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im += s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

/** THD in percent (harmonics 2..10 against the fundamental) of the last part of `out`. */
double thdPercent (const Signal& out, double f0, int cycles = 100)
{
    const double a1 = harmonicAmp (out, f0, 1, cycles);
    double rest = 0.0;
    for (int k = 2; k <= 10; ++k)
    {
        const double a = harmonicAmp (out, f0, k, cycles);
        rest += a * a;
    }
    return 100.0 * std::sqrt (rest) / std::max (1.0e-12, a1);
}

double measureThd (int channel, double gainKnob, int cab = kCabOff, double levelDb = -12.0, double f0 = 220.0)
{
    Rig<Plugin> rig;
    configure (rig, channel, cab);
    rig.set (ids::gain, (float) gainKnob);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.4), f0, levelDb));
    return thdPercent (out.l, f0);
}

/** Welch power spectrum (Hann, 8192 points, 50 % overlap) of s[start..]; returns bins 0..4096. */
std::vector<double> welch (const Signal& s, size_t start, int order = 13)
{
    const int n = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> buf ((size_t) n);
    std::vector<double> power ((size_t) n / 2 + 1, 0.0);
    int count = 0;
    for (size_t pos = start; pos + (size_t) n <= s.size(); pos += (size_t) n / 2)
    {
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n);
            buf[(size_t) i] = { (double) s[pos + (size_t) i] * w, 0.0 };
        }
        fft.forward (buf.data());
        for (int k = 0; k <= n / 2; ++k)
            power[(size_t) k] += buf[(size_t) k].re * buf[(size_t) k].re + buf[(size_t) k].im * buf[(size_t) k].im;
        ++count;
    }
    for (auto& p : power)
        p /= std::max (1, count);
    return power;
}

/** Level (dB) of a spectrum around f (width in octaves). */
double bandDb (const std::vector<double>& power, double f, double octaves = 1.0 / 3.0, int order = 13)
{
    const double n = (double) (1 << order);
    const double fs = ofxtest::sampleRate();
    const int lo = std::max (1, (int) std::floor (f * std::pow (2.0, -octaves * 0.5) * n / fs));
    const int hi = std::min ((int) power.size() - 1, (int) std::ceil (f * std::pow (2.0, octaves * 0.5) * n / fs));
    double acc = 0.0;
    for (int k = lo; k <= hi; ++k)
        acc += power[(size_t) k];
    return 10.0 * std::log10 (std::max (1.0e-30, acc / (double) std::max (1, hi - lo + 1)));
}

Signal whiteNoise (double seconds, float amp = 0.03f, unsigned seed = 3)
{
    return ofxtest::noise (ofxtest::samples (seconds), amp, seed);
}

/** Level of a noise run in a band, relative to another configuration of the same noise. */
std::vector<double> noiseSpectrum (Rig<Plugin>& rig, double seconds = 2.0, float amp = 0.03f)
{
    const auto out = rig.run (whiteNoise (seconds, amp));
    return welch (out.l, (size_t) ofxtest::samples (0.5));
}

/** Synthetic plucked guitar: six notes with decaying harmonics, peak normalised to peakDb. */
Signal pluckedGuitar (double seconds, double peakDb)
{
    const double fs = ofxtest::sampleRate();
    const int n = ofxtest::samples (seconds);
    const double notes[6] = { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
    Signal s ((size_t) n, 0.0f);
    for (int note = 0; note < 6; ++note)
    {
        const int start = (int) (0.5 * fs * note);
        for (int i = start; i < n; ++i)
        {
            const double t = (double) (i - start) / fs;
            double v = 0.0;
            for (int h = 1; h <= 10; ++h)
                v += std::sin (2.0 * ofxtest::kTestPi * notes[note] * h * t + 0.3 * h) / h * std::exp (-t * (1.2 + 0.8 * h));
            s[(size_t) i] += (float) (v * (1.0 - std::exp (-t * 400.0)));
        }
    }
    const double scale = ofxtest::fromDb (peakDb) / std::max (1.0e-9, ofxtest::peakLinear (s));
    for (auto& v : s)
        v = (float) (v * scale);
    return s;
}

double maxStep (const Signal& s, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (from, 1); i < std::min (to, s.size()); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}

/** Writes a mono 32 bit float WAV file with the given taps at the given rate. */
juce::File writeWav (const std::vector<float>& taps, double rate, const juce::String& name)
{
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), rate, 1, 32, {}, 0));
    if (writer != nullptr)
    {
        stream.release();
        juce::AudioBuffer<float> b (1, (int) taps.size());
        for (size_t i = 0; i < taps.size(); ++i)
            b.setSample (0, (int) i, taps[i]);
        writer->writeFromAudioSampleBuffer (b, 0, (int) taps.size());
    }
    return file;
}
} // namespace

// ================================================================================================ distortion targets
OFX_TEST (thd_targets_at_gain_5)
{
    // 220 Hz, -12 dBFS, gain 5, quality 4x, cabinet Off (the cabinet only filters; the targets are about the head)
    const double clean = measureThd (kClean, 5.0), crunch = measureThd (kCrunch, 5.0), lead = measureThd (kLead, 5.0),
                 bass = measureThd (kBassChannel, 5.0);
    std::printf ("    THD at 220 Hz, -12 dBFS, gain 5: Clean %.2f %%, Crunch %.2f %%, Lead %.2f %%, Bass %.2f %%\n", clean, crunch, lead, bass);
    OFX_CHECK (clean < 3.0);
    OFX_CHECK (crunch > 8.0 && crunch < 25.0);
    OFX_CHECK (lead > 30.0);
    OFX_CHECK (bass < 8.0);
    // the same through the default cabinet (information)
    std::printf ("    with Closed 4x12: Clean %.2f %%, Crunch %.2f %%, Lead %.2f %%, Bass %.2f %%\n", measureThd (kClean, 5.0, kCabClosed4x12),
                 measureThd (kCrunch, 5.0, kCabClosed4x12), measureThd (kLead, 5.0, kCabClosed4x12),
                 measureThd (kBassChannel, 5.0, kCabClosed4x12));
}

OFX_TEST (harmonics_rise_with_gain)
{
    for (int ch : { (int) kClean, (int) kCrunch, (int) kLead, (int) kBassChannel })
    {
        const double a = measureThd (ch, 2.0), b = measureThd (ch, 5.0), c = measureThd (ch, 8.0);
        std::printf ("    %s THD at gain 2 / 5 / 8: %.2f / %.2f / %.2f %%\n", kChannelNames[ch], a, b, c);
        OFX_CHECK (a < b && b < c);
    }
}

OFX_TEST (no_aliasing_at_maximum_gain)
{
    // Lead, gain 10, 1245 Hz at -12 dBFS, cabinet Off; non-harmonic products 200 Hz..15 kHz relative to the fundamental
    for (int quality : { (int) kQuality4x, (int) kQuality8x })
    {
        Rig<Plugin> rig;
        configure (rig, kLead, kCabOff, quality);
        rig.set (ids::gain, 10.0f);
        const double f0 = 1245.0, fs = ofxtest::sampleRate();
        const int order = 16, n = 1 << order;
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5) + n, f0, -12.0));
        std::vector<ofx::dsp::Cpx> buf ((size_t) n);
        const size_t start = out.l.size() - (size_t) n;
        for (int i = 0; i < n; ++i)
        {
            const double a = 2.0 * ofxtest::kTestPi * i / (n - 1);
            const double w = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a);
            buf[(size_t) i] = { out.l[start + (size_t) i] * w, 0.0 };
        }
        ofx::dsp::Fft fft (order);
        fft.forward (buf.data());
        const double df = fs / n;
        std::vector<double> p ((size_t) n / 2);
        for (int k = 0; k < n / 2; ++k)
            p[(size_t) k] = buf[(size_t) k].re * buf[(size_t) k].re + buf[(size_t) k].im * buf[(size_t) k].im;
        const int kf = (int) std::lround (f0 / df);
        double pf = 0.0;
        for (int k = kf - 5; k <= kf + 5; ++k)
            pf += p[(size_t) k];
        double sum = 0.0, maxLine = 0.0, maxHz = 0.0;
        for (int k = (int) (200.0 / df); k < (int) (15000.0 / df); ++k)
        {
            const double f = k * df, hn = f / f0;
            if (std::abs (hn - std::round (hn)) * f0 < 6.0 * df) // +-6 bins around a harmonic
                continue;
            sum += p[(size_t) k];
            if (p[(size_t) k] > maxLine)
            {
                maxLine = p[(size_t) k];
                maxHz = f;
            }
        }
        const double totalDb = 10.0 * std::log10 (sum / pf), lineDb = 10.0 * std::log10 (maxLine / pf);
        const double limit = quality == kQuality8x ? -70.0 : -60.0;
        std::printf ("    %s: non-harmonic power %.1f dBc, strongest line %.1f dBc at %.0f Hz (limit %.0f)\n", quality == kQuality8x ? "8x" : "4x", totalDb,
                     lineDb, maxHz, limit);
        OFX_CHECK (totalDb < limit);
        OFX_CHECK (lineDb < limit);
    }
}

// ================================================================================================ tone, noise, gate, sag
OFX_TEST (tone_controls_move_their_band)
{
    // Clean channel, white noise in the linear range, cabinet Off, presence 0
    auto spectrumWith = [] (const char* id, float value)
    {
        Rig<Plugin> rig;
        configure (rig, kClean);
        rig.set (ids::presence, 0.0f);
        rig.set (ids::sag, 0.0f);
        rig.set (id, value);
        return noiseSpectrum (rig);
    };
    const struct
    {
        const char* id;
        double f;
        const char* name;
    } controls[3] = { { ids::bass, 100.0, "bass at 100 Hz" }, { ids::mid, 500.0, "mid at 500 Hz" }, { ids::treble, 4000.0, "treble at 4 kHz" } };
    for (const auto& c : controls)
    {
        const double lo = bandDb (spectrumWith (c.id, 0.0f), c.f), hi = bandDb (spectrumWith (c.id, 10.0f), c.f);
        std::printf ("    %s: %.1f dB (0) to %.1f dB (10), range %.1f dB\n", c.name, lo, hi, hi - lo);
        OFX_CHECK (hi - lo >= 6.0);
    }
    for (int ch : { (int) kCrunch, (int) kLead, (int) kBassChannel })
    {
        auto spec = [ch] (const char* id, float value)
        {
            Rig<Plugin> rig;
            configure (rig, ch);
            rig.set (ids::gain, 1.0f);
            rig.set (ids::sag, 0.0f);
            rig.set (ids::presence, 0.0f);
            rig.set (id, value);
            return noiseSpectrum (rig, 2.0, 0.01f);
        };
        const double bs = bandDb (spec (ids::bass, 10.0f), 100.0) - bandDb (spec (ids::bass, 0.0f), 100.0);
        const double tr = bandDb (spec (ids::treble, 10.0f), 4000.0) - bandDb (spec (ids::treble, 0.0f), 4000.0);
        const double md = bandDb (spec (ids::mid, 10.0f), 500.0) - bandDb (spec (ids::mid, 0.0f), 500.0);
        std::printf ("    %s: bass %.1f dB, mid %.1f dB, treble %.1f dB\n", kChannelNames[ch], bs, md, tr);
        OFX_CHECK (bs >= 6.0 && md >= 6.0 && tr >= 6.0);
    }
}

OFX_TEST (idle_output_is_silent)
{
    double worst = -300.0;
    for (int ch = 0; ch < kNumChannels; ++ch)
        for (int pedal : { (int) kPedalOff, (int) kPedalFuzz })
        {
            Rig<Plugin> rig;
            configure (rig, ch, kCabClosed4x12);
            rig.set (ids::pedal, (float) pedal);
            rig.set (ids::gain, 10.0f);
            rig.set (ids::master, 10.0f);
            rig.set (ids::compOn, 1.0f);
            rig.set (ids::wahMode, (float) kWahAuto);
            const auto out = rig.run (ofxtest::silence (ofxtest::samples (1.5)));
            worst = std::max (worst, ofxtest::peakDb (out.l, (size_t) ofxtest::samples (0.5)));
            const auto tiny = rig.run (ofxtest::denormal (ofxtest::samples (0.5)));
            worst = std::max (worst, ofxtest::peakDb (tiny.l));
        }
    std::printf ("    idle output peak (silence, denormals), every channel, gain 10, master 10: %.1f dBFS\n", worst);
    OFX_CHECK (worst < -80.0);
}

OFX_TEST (gate_closes_hiss)
{
    // a burst opens the gate, then hiss at -70 dBFS RMS; threshold -60 dB
    auto tailLevel = [] (bool gate)
    {
        Rig<Plugin> rig;
        configure (rig, kClean);
        rig.set (ids::gateOn, gate ? 1.0f : 0.0f);
        rig.set (ids::gateThreshold, -60.0f);
        const double rms = ofxtest::fromDb (-70.0), amp = rms * std::sqrt (3.0);
        const auto in = ofxtest::concat ({ ofxtest::sine (ofxtest::samples (0.3), 220.0, -20.0), ofxtest::noise (ofxtest::samples (1.5), (float) amp, 9) });
        const auto out = rig.run (in);
        return ofxtest::rmsDb (out.l, in.size() - (size_t) ofxtest::samples (0.5));
    };
    const double on = tailLevel (true), off = tailLevel (false);
    std::printf("    hiss at -70 dBFS after a burst: gate off %.1f dBFS, gate on %.1f dBFS (reduction %.1f dB)\n", off, on, off - on);
    OFX_CHECK (off - on > 30.0);

    // the open gate passes a note at -30 dBFS unchanged, and the threshold follows the control
    Rig<Plugin> rig;
    configure (rig, kClean);
    rig.set (ids::gain, 2.0f);
    const auto in = ofxtest::sine (ofxtest::samples (1.6), 330.0, -30.0);
    const double dry = ofxtest::rmsDb (rig.run (in).l, in.size() - (size_t) ofxtest::samples (0.3));
    Rig<Plugin> rigG;
    configure (rigG, kClean);
    rigG.set (ids::gain, 2.0f);
    rigG.set (ids::gateOn, 1.0f);
    rigG.set (ids::gateThreshold, -60.0f);
    const double gated = ofxtest::rmsDb (rigG.run (in).l, in.size() - (size_t) ofxtest::samples (0.3));
    std::printf ("    -30 dBFS tone, gate -60 dB: %.2f dBFS, without gate %.2f dBFS\n", gated, dry);
    OFX_CHECK_NEAR (gated, dry, 0.3);
    Rig<Plugin> rigH;
    configure (rigH, kClean);
    rigH.set (ids::gain, 2.0f);
    rigH.set (ids::gateOn, 1.0f);
    rigH.set (ids::gateThreshold, -20.0f);
    const double shut = ofxtest::rmsDb (rigH.run (in).l, in.size() - (size_t) ofxtest::samples (0.3));
    std::printf ("    same tone, gate -20 dB: %.1f dBFS\n", shut);
    OFX_CHECK (shut < dry - 40.0);
}

OFX_TEST (full_scale_noise_is_bounded)
{
    double worst = 0.0;
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        Rig<Plugin> rig;
        configure (rig, ch, kCabClosed4x12);
        rig.set (ids::gain, 10.0f);
        rig.set (ids::master, 10.0f);
        rig.set (ids::output, 24.0f);
        rig.set (ids::pedal, (float) kPedalBoost);
        rig.set (ids::pedalDrive, 100.0f);
        rig.set (ids::pedalLevel, 24.0f);
        const auto out = rig.run (ofxtest::noise (ofxtest::samples (1.0), 1.0f, 17));
        OFX_CHECK (ofxtest::isBounded (out.l, 33.0f));
        worst = std::max (worst, ofxtest::peakLinear (out.l));
    }
    std::printf ("    full scale noise, everything at maximum, output +24 dB: peak %.2f (limit 32)\n", worst);
    OFX_CHECK (worst <= 32.0);
}

OFX_TEST (sag_lowers_the_tail_of_an_attack)
{
    auto drop = [] (double sag)
    {
        Rig<Plugin> rig;
        configure (rig, kCrunch);
        rig.set (ids::sag, (float) sag);
        rig.set (ids::gain, 6.0f);
        rig.set (ids::master, 8.0f);
        const auto out = rig.run (ofxtest::concat ({ ofxtest::silence (ofxtest::samples (0.2)), ofxtest::sine (ofxtest::samples (1.2), 220.0, -8.0) }));
        const double early = rmsDbRange (out.l, 0.2 + 0.002, 0.2 + 0.011), late = rmsDbRange (out.l, 0.2 + 0.8, 0.2 + 1.1);
        return late - early;
    };
    const double d0 = drop (0.0), d100 = drop (100.0);
    std::printf ("    level of the tail relative to the attack: sag 0 %.2f dB, sag 100 %.2f dB (extra drop %.2f dB)\n", d0, d100, d0 - d100);
    OFX_CHECK (d0 - d100 > 1.5);
}

// ================================================================================================ cabinets
OFX_TEST (cabinets_are_distinct_and_roll_off)
{
    const double fs = ofxtest::sampleRate();
    const int order = 14, n = 1 << order;
    std::vector<std::vector<double>> db (4);
    const double centres[] = { 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000 };
    for (int t = 0; t < 4; ++t)
    {
        Cabinet c;
        c.prepare (fs);
        c.setType (kCabOpen1x12 + t);
        Signal in = ofxtest::impulse (n + 2000, 0, 1.0f), out (in.size());
        c.process (in.data(), out.data(), (int) in.size());
        ofx::dsp::Fft fft (order);
        std::vector<ofx::dsp::Cpx> buf ((size_t) n);
        for (int i = 0; i < n; ++i)
            buf[(size_t) i] = { (double) out[(size_t) i], 0.0 };
        fft.forward (buf.data());
        for (double f : centres)
        {
            const int k = (int) std::lround (f * n / fs);
            double acc = 0.0;
            int cnt = 0;
            for (int j = std::max (1, (int) (k * 0.88)); j <= (int) (k * 1.12) + 1; ++j, ++cnt)
                acc += buf[(size_t) j].re * buf[(size_t) j].re + buf[(size_t) j].im * buf[(size_t) j].im;
            db[(size_t) t].push_back (10.0 * std::log10 (acc / std::max (1, cnt)));
        }
    }
    for (int t = 0; t < 4; ++t)
    {
        const size_t i2k = 14, i10k = 21;
        const double roll = db[(size_t) t][i10k] - db[(size_t) t][i2k];
        std::printf ("    %s: 10 kHz relative to 2 kHz %.1f dB\n", kCabNames[kCabOpen1x12 + t], roll);
        OFX_CHECK (roll < -18.0);
    }
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b)
        {
            double maxDiff = 0.0;
            for (size_t i = 0; i < db[0].size(); ++i)
                maxDiff = std::max (maxDiff, std::abs (db[(size_t) a][i] - db[(size_t) b][i]));
            std::printf ("    %s against %s: largest difference %.1f dB\n", kCabNames[kCabOpen1x12 + a], kCabNames[kCabOpen1x12 + b], maxDiff);
            OFX_CHECK (maxDiff > 3.0);
        }

    // microphone: the centre is brighter than the edge, distance takes lows away
    auto level = [&] (double pos, double dist, double f)
    {
        Cabinet c;
        c.prepare (fs);
        c.setType (kCabClosed4x12);
        c.setMic (pos, dist);
        Signal in = ofxtest::sine (ofxtest::samples (0.5), f, -20.0), out (in.size());
        c.process (in.data(), out.data(), (int) in.size());
        return ofxtest::rmsDb (out, in.size() / 2);
    };
    const double centreHi = level (0.0, 0.15, 3000.0), edgeHi = level (1.0, 0.15, 3000.0);
    const double nearLo = level (0.35, 0.0, 120.0), farLo = level (0.35, 1.0, 120.0);
    std::printf ("    mic centre vs edge at 3 kHz: %.1f dB; close vs far at 120 Hz: %.1f dB\n", centreHi - edgeHi, nearLo - farLo);
    OFX_CHECK (centreHi - edgeHi > 3.0);
    OFX_CHECK (nearLo - farLo > 2.0);

    // through the plugin the cabinets differ from each other and from Off
    Rig<Plugin> off;
    configure (off, kClean, kCabOff);
    const auto so = noiseSpectrum (off);
    for (int t = 0; t < 4; ++t)
    {
        Rig<Plugin> rig;
        configure (rig, kClean, kCabOpen1x12 + t);
        const auto s = noiseSpectrum (rig);
        std::printf ("    plugin: %s at 10 kHz %.1f dB, at 2 kHz %.1f dB relative to Off\n", kCabNames[kCabOpen1x12 + t], bandDb (s, 10000.0) - bandDb (so, 10000.0),
                     bandDb (s, 2000.0) - bandDb (so, 2000.0));
        OFX_CHECK (bandDb (s, 10000.0) - bandDb (s, 2000.0) < bandDb (so, 10000.0) - bandDb (so, 2000.0) - 12.0);
    }
}

OFX_TEST (impulse_response_file_is_applied_exactly)
{
    const double fs = ofxtest::sampleRate();
    // component level: the first 100 ms of random taps, compared with a direct convolution delayed by 64 samples
    {
        const int taps = (int) std::ceil (kMaxIrSeconds * fs);
        std::mt19937 rng (5);
        std::uniform_real_distribution<double> d (-1.0, 1.0);
        std::vector<double> ir ((size_t) taps);
        for (int i = 0; i < taps; ++i)
            ir[(size_t) i] = d (rng) * std::exp (-3.0 * i / taps) * 0.3;
        Cabinet c;
        c.prepare (fs);
        c.setType (kCabFile);
        c.setKernelImmediate (ir.data(), taps);
        const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.5f, 7);
        Signal out (in.size());
        for (size_t pos = 0; pos < in.size(); pos += 480)
            c.process (in.data() + pos, out.data() + pos, (int) std::min<size_t> (480, in.size() - pos));
        Signal ref (in.size(), 0.0f);
        for (size_t n = 0; n < in.size(); ++n)
        {
            double acc = 0.0;
            for (int k = 0; k < taps && (int) n - kCabinetDelay - k >= 0; ++k)
                acc += ir[(size_t) k] * in[n - (size_t) kCabinetDelay - (size_t) k];
            ref[n] = (float) acc;
        }
        const double nul = ofxtest::nullDb (out, ref);
        std::printf ("    Cabinet File against direct convolution (%d taps): %.1f dB\n", taps, nul);
        OFX_CHECK (nul < -100.0);

        // latency of every path is the same
        auto peakAt = [&] (int type)
        {
            Cabinet cc;
            cc.prepare (fs);
            cc.setType (type);
            const double one = 1.0;
            cc.setKernelImmediate (&one, 1);
            Signal imp = ofxtest::impulse (2000, 100, 1.0f), o (imp.size());
            cc.process (imp.data(), o.data(), (int) imp.size());
            return (int) ofxtest::peakPosition (o) - 100;
        };
        std::printf ("    cabinet delay: Off %d, File %d samples\n", peakAt (kCabOff), peakAt (kCabFile));
        OFX_CHECK (peakAt (kCabOff) == kCabinetDelay && peakAt (kCabFile) == kCabinetDelay);
    }

    // plugin level: a file with taps at the host rate; the cabinet is the last stage, so the result must be the
    // output with the cabinet Off, scaled and delayed
    const int d5 = (int) std::lround (0.005 * fs), d10 = (int) std::lround (0.010 * fs);
    std::vector<float> taps ((size_t) d10 + 1, 0.0f);
    taps[0] = 1.0f;
    taps[(size_t) d5] = 0.5f;
    taps[(size_t) d10] = -0.25f;
    const auto file = writeWav (taps, fs, "ofx_amp_test_ir_a.wav");
    const auto input = ofxtest::concat ({ ofxtest::silence (ofxtest::samples (0.15)), pluckedGuitar (1.0, -12.0) });

    Rig<Plugin> ref;
    configure (ref, kCrunch, kCabOff);
    const auto refOut = ref.run (input);

    Rig<Plugin> rig;
    configure (rig, kCrunch, kCabOff);
    rig.proc.loadImpulseResponse (file);
    OFX_CHECK (rig.proc.waitForIrLoad());
    OFX_CHECK (rig.proc.getIrStatus() == kIrReady);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::cabinet), (float) kCabFile));
    const auto out = rig.run (input);
    Signal expect (input.size(), 0.0f);
    for (size_t i = 0; i < input.size(); ++i)
    {
        double v = refOut.l[i];
        if (i >= (size_t) d5)
            v += 0.5 * refOut.l[i - (size_t) d5];
        if (i >= (size_t) d10)
            v -= 0.25 * refOut.l[i - (size_t) d10];
        expect[i] = (float) v;
    }
    const size_t from = (size_t) ofxtest::samples (0.2);
    Signal a (out.l.begin() + (std::ptrdiff_t) from, out.l.end()), b (expect.begin() + (std::ptrdiff_t) from, expect.end());
    const double nul = ofxtest::nullDb (a, b);
    std::printf ("    plugin with a 3-tap file against the Off output scaled and delayed: %.1f dB\n", nul);
    OFX_CHECK (nul < -90.0);

    // the path is stored in the state and loaded again
    juce::MemoryBlock state;
    rig.proc.getStateInformation (state);
    Rig<Plugin> other;
    other.proc.setStateInformation (state.getData(), (int) state.getSize());
    OFX_CHECK (other.proc.getImpulseResponseFile() == file);
    OFX_CHECK (other.proc.waitForIrLoad());
    OFX_CHECK (other.proc.getIrStatus() == kIrReady);

    // a file at another sample rate is resampled: a delay of 441 / 480 samples at the file rate (10 ms) keeps its place
    const double otherRate = fs > 50000.0 ? 48000.0 : 22050.0;
    const int fileDelay = fs > 50000.0 ? 480 : 220;
    const int hostDelay = (int) std::lround (fileDelay * fs / otherRate);
    std::vector<float> delayed ((size_t) fileDelay + 40, 0.0f);
    delayed[(size_t) fileDelay] = 1.0f;
    const auto file2 = writeWav (delayed, otherRate, "ofx_amp_test_ir_b.wav");
    {
        std::vector<double> dec;
        const bool ok = decodeImpulseResponse (file2, fs, dec);
        const size_t pk = dec.empty() ? 0 : (size_t) (std::max_element (dec.begin(), dec.end(), [] (double a, double b) { return std::abs (a) < std::abs (b); }) - dec.begin());
        std::printf ("    decoded %d taps, peak %.4f at %d (expected %d)\n", (int) dec.size(), dec.empty() ? 0.0 : dec[pk], (int) pk, hostDelay);
        OFX_CHECK (ok && pk == (size_t) hostDelay);
    }
    Rig<Plugin> rs;
    configure (rs, kCrunch, kCabOff);
    rs.proc.loadImpulseResponse (file2);
    OFX_CHECK (rs.proc.waitForIrLoad());
    OFX_CHECK (rs.proc.getIrStatus() == kIrReady);
    const auto outRs = rs.run (input);
    Signal e2 (input.size(), 0.0f);
    for (size_t i = (size_t) hostDelay; i < input.size(); ++i)
        e2[i] = refOut.l[i - (size_t) hostDelay];
    Signal a2 (outRs.l.begin() + (std::ptrdiff_t) from, outRs.l.end()), b2 (e2.begin() + (std::ptrdiff_t) from, e2.end());
    const double nul2 = ofxtest::nullDb (a2, b2);
    {
        int bestLag = 0;
        double best = -1.0;
        for (int lag = 0; lag < 3000; ++lag)
        {
            double acc = 0.0;
            for (size_t i = from + 3000; i < input.size() - 100; i += 3)
                acc += (double) outRs.l[i] * (double) refOut.l[i - (size_t) lag];
            if (acc > best)
            {
                best = acc;
                bestLag = lag;
            }
        }
        std::printf ("    best lag between the File output and the Off output: %d samples (expected %d), rms out %.1f dB, expected %.1f dB, null %.1f\n", bestLag,
                     hostDelay, ofxtest::rmsDb (a2), ofxtest::rmsDb (b2), nul2);
    }
    std::printf ("    file at %.0f Hz (%d samples of delay) resampled to %.0f Hz (%d samples), null against the delayed output: %.1f dB\n", otherRate, fileDelay, fs,
                 hostDelay, nul2);
    OFX_CHECK (nul2 < -30.0);

    // only the first 100 ms count: a late tap is ignored
    std::vector<float> late ((size_t) std::lround (0.25 * fs), 0.0f);
    late[0] = 1.0f;
    late[(size_t) std::lround (0.2 * fs)] = 1.0f;
    const auto file3 = writeWav (late, fs, "ofx_amp_test_ir_c.wav");
    Rig<Plugin> rl;
    configure (rl, kCrunch, kCabOff);
    rl.proc.loadImpulseResponse (file3);
    OFX_CHECK (rl.proc.waitForIrLoad());
    const auto outL = rl.run (input);
    Signal a3 (outL.l.begin() + (std::ptrdiff_t) from, outL.l.end()), b3 (refOut.l.begin() + (std::ptrdiff_t) from, refOut.l.end());
    const double nul3 = ofxtest::nullDb (a3, b3);
    std::printf ("    file with a tap at 200 ms against the plain output (the tap must be ignored): %.1f dB\n", nul3);
    OFX_CHECK (nul3 < -90.0);

    file.deleteFile();
    file2.deleteFile();
    file3.deleteFile();
}

OFX_TEST (missing_file_falls_back_to_closed_4x12)
{
    const auto input = ofxtest::concat ({ ofxtest::silence (ofxtest::samples (0.1)), pluckedGuitar (0.8, -12.0) });
    Rig<Plugin> ref;
    configure (ref, kCrunch, kCabClosed4x12);
    const auto refOut = ref.run (input);

    // File selected, no path at all
    Rig<Plugin> none;
    configure (none, kCrunch, kCabFile);
    const auto outNone = none.run (input);
    OFX_CHECK (none.proc.getIrStatus() == kIrNone);
    const double n1 = ofxtest::nullDb (outNone.l, refOut.l);

    // a path that does not exist
    Rig<Plugin> miss;
    configure (miss, kCrunch, kCabOff);
    miss.proc.loadImpulseResponse (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ofx_amp_no_such_file.wav"));
    OFX_CHECK (miss.proc.waitForIrLoad());
    OFX_CHECK (miss.proc.getIrStatus() == kIrMissing);
    OFX_CHECK (ofxtest::paramNear (miss.get (ids::cabinet), (float) kCabFile)); // the parameter is not rewritten
    const auto outMiss = miss.run (input);
    const double n2 = ofxtest::nullDb (outMiss.l, refOut.l);

    // a file that is not audio
    auto junk = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ofx_amp_junk.wav");
    junk.replaceWithText ("this is not a wave file");
    Rig<Plugin> bad;
    configure (bad, kCrunch, kCabOff);
    bad.proc.loadImpulseResponse (junk);
    OFX_CHECK (bad.proc.waitForIrLoad());
    OFX_CHECK (bad.proc.getIrStatus() == kIrMissing);
    const auto outBad = bad.run (input);
    const double n3 = ofxtest::nullDb (outBad.l, refOut.l);
    junk.deleteFile();
    std::printf ("    File without path / missing file / unreadable file against Closed 4x12: %.1f / %.1f / %.1f dB\n", n1, n2, n3);
    OFX_CHECK (n1 < -100.0 && n2 < -100.0 && n3 < -100.0);
}

// ================================================================================================ latency, switching, block size
OFX_TEST (latency_is_small_and_constant)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    const int base = rig.proc.getLatencySamples();
    std::printf ("    reported latency %d samples = %.2f ms (oversampler part %d, cabinet %d)\n", base, 1000.0 * base / fs, rig.proc.getLatencyBreakdownOversampler(),
                 kCabinetDelay);
    OFX_CHECK (1000.0 * base / fs < 3.0);
    OFX_CHECK (base == rig.proc.getLatencyBreakdownOversampler() + kCabinetDelay);
    bool same = true;
    for (int q = 0; q < kNumQualities; ++q)
        for (int ch = 0; ch < kNumChannels; ++ch)
            for (int cab = 0; cab < kNumCabinets; ++cab)
            {
                configure (rig, ch, cab, q);
                rig.set (ids::pedal, (float) ((q + ch + cab) % kNumPedals));
                rig.set (ids::wahMode, (float) (ch % 4));
                rig.run (ofxtest::silence (2048));
                same = same && rig.proc.getLatencySamples() == base;
            }
    OFX_CHECK (same);
    OFX_CHECK (rig.proc.getLatencySamples() == base);
}

OFX_TEST (impulse_peak_sits_at_the_reported_latency)
{
    // Clean, gain 0, cabinet Off: the head is linear for this impulse; the band limits of the head (coupling and
    // transformer filters) smear the peak by a few samples, tolerance 70 microseconds
    for (int q = 0; q < kNumQualities; ++q)
    {
        Rig<Plugin> rig;
        configure (rig, kClean, kCabOff, q);
        rig.set (ids::gain, 0.0f);
        rig.set (ids::sag, 0.0f);
        const int latency = rig.proc.getLatencySamples();
        const auto out = rig.run (ofxtest::impulse (ofxtest::samples (0.3), 1000, 0.5f), 333);
        const int measured = (int) ofxtest::peakPosition (out.l) - 1000;
        std::printf ("    quality %d: impulse peak delayed by %d samples, reported %d\n", q, measured, latency);
        OFX_CHECK (std::abs (measured - latency) <= (int) std::ceil (ofxtest::sampleRate() * 70.0e-6));
    }
}

OFX_TEST (switching_does_not_click)
{
    const double f0 = 400.0;
    const double fs = ofxtest::sampleRate();
    struct Change
    {
        const char* name;
        const char* id;
        float value;
    };
    const Change changes[] = { { "channel Lead", ids::channel, (float) kLead },       { "channel Clean", ids::channel, (float) kClean },
                               { "cabinet Open 1x12", ids::cabinet, (float) kCabOpen1x12 }, { "cabinet Off", ids::cabinet, (float) kCabOff },
                               { "pedal Overdrive", ids::pedal, (float) kPedalOverdrive }, { "pedal Fuzz", ids::pedal, (float) kPedalFuzz },
                               { "pedal Off", ids::pedal, (float) kPedalOff },        { "quality 8x", ids::quality, (float) kQuality8x },
                               { "quality 2x", ids::quality, (float) kQuality2x } };
    Rig<Plugin> rig;
    configure (rig, kCrunch, kCabClosed4x12);
    rig.set (ids::gain, 3.0f);
    const auto warm = rig.run (ofxtest::sine (ofxtest::samples (0.5), f0, -18.0));
    double worstRatio = 0.0;
    for (const auto& c : changes)
    {
        const auto before = rig.run (ofxtest::sine (ofxtest::samples (0.2), f0, -18.0));
        const double steady0 = maxStep (before.l, before.l.size() / 2, before.l.size());
        rig.set (c.id, c.value);
        const auto during = rig.run (ofxtest::sine (ofxtest::samples (0.4), f0, -18.0));
        const auto after = rig.run (ofxtest::sine (ofxtest::samples (0.3), f0, -18.0));
        const double steady1 = maxStep (after.l, after.l.size() / 2, after.l.size());
        const double step = maxStep (during.l, 0, during.l.size());
        {
            size_t at = 1;
            double m = 0.0;
            for (size_t i = 1; i < during.l.size(); ++i)
                if (std::abs (during.l[i] - during.l[i - 1]) > m)
                {
                    m = std::abs (during.l[i] - during.l[i - 1]);
                    at = i;
                }
            std::printf ("      max step at %.1f ms after the change\n", 1000.0 * (double) at / fs);
        }
        const double ratio = step / std::max (steady0, steady1);
        worstRatio = std::max (worstRatio, ratio);
        std::printf ("    %-18s largest step %.4f, steady steps %.4f / %.4f, ratio %.2f\n", c.name, step, steady0, steady1, ratio);
        OFX_CHECK (ratio < 1.3);
        OFX_CHECK (ofxtest::isBounded (during.l, 32.0f));
    }
    (void) fs;
    (void) warm;
    std::printf ("    worst ratio %.2f\n", worstRatio);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const auto input = pluckedGuitar (1.5, -10.0);
    auto run = [&] (const std::vector<int>& blocks)
    {
        Rig<Plugin> rig (false, 8192);
        configure (rig, kLead, kCabCombo2x10, kQuality4x);
        rig.set (ids::pedal, (float) kPedalOverdrive);
        rig.set (ids::wahMode, (float) kWahAuto);
        rig.set (ids::compOn, 1.0f);
        rig.set (ids::gateOn, 1.0f);
        return rig.run (input, input, nullptr, nullptr, blocks).l;
    };
    const auto a = run ({ 480 });
    const auto b = run ({ 1, 13, 64, 1000, 31, 4096, 7, 32, 33 });
    const auto c = run ({ 8192 });
    const double n1 = ofxtest::nullDb (a, b), n2 = ofxtest::nullDb (a, c);
    std::printf ("    480 against mixed small blocks: %.1f dB, against 8192: %.1f dB\n", n1, n2);
    OFX_CHECK (n1 < -120.0 && n2 < -120.0);
}

// ================================================================================================ wah, MIDI, pedals, compressor, tuner
static double peakOfRatio (const std::vector<double>& on, const std::vector<double>& off, double lo, double hi)
{
    const double fs = ofxtest::sampleRate();
    const double binHz = fs / 8192.0;
    double best = -1.0e9, bestF = 0.0;
    for (double f = lo; f <= hi; f *= 1.02)
    {
        const double r = bandDb (on, f, 0.2) - bandDb (off, f, 0.2);
        if (r > best)
        {
            best = r;
            bestF = f;
        }
    }
    (void) binHz;
    return bestF;
}

OFX_TEST (wah_peak_follows_the_position)
{
    Rig<Plugin> off;
    configure (off, kClean);
    const auto so = noiseSpectrum (off, 3.0);
    double previous = 0.0;
    for (double pos : { 0.0, 50.0, 100.0 })
    {
        Rig<Plugin> rig;
        configure (rig, kClean);
        rig.set (ids::wahMode, (float) kWahPedal);
        rig.set (ids::wahPosition, (float) pos);
        const double f = peakOfRatio (noiseSpectrum (rig, 3.0), so, 250.0, 3200.0);
        const double expected = Wah::frequencyAt (pos * 0.01);
        std::printf ("    wah position %.0f %%: peak at %.0f Hz (filter centre %.0f Hz)\n", pos, f, expected);
        OFX_CHECK (f > expected * 0.75 && f < expected * 1.33);
        OFX_CHECK (f > previous);
        previous = f;
    }
}

OFX_TEST (midi_moves_the_wah_and_keeps_the_last_value)
{
    Rig<Plugin> off;
    configure (off, kClean);
    const auto so = noiseSpectrum (off, 3.0);
    auto peakFor = [&] (int controller, int value)
    {
        Rig<Plugin> rig;
        configure (rig, kClean);
        rig.set (ids::wahMode, (float) kWahMidi);
        rig.set (ids::wahPosition, 50.0f);
        rig.midi.addEvent (juce::MidiMessage::controllerEvent (1, controller, value), 0);
        const auto s = noiseSpectrum (rig, 3.0);
        return std::make_pair (peakOfRatio (s, so, 250.0, 3200.0), rig.proc.getMidiWahPosition());
    };
    const auto low = peakFor (11, 0), high = peakFor (11, 127), cc4 = peakFor (4, 127);
    std::printf ("    CC 11 = 0: peak %.0f Hz (position %.2f); CC 11 = 127: %.0f Hz (%.2f); CC 4 = 127: %.0f Hz (%.2f)\n", low.first, low.second, high.first, high.second,
                 cc4.first, cc4.second);
    OFX_CHECK (high.first > low.first * 3.0);
    OFX_CHECK (std::abs (cc4.first - high.first) < 0.2 * high.first);
    OFX_CHECK_NEAR (high.second, 1.0, 0.01);

    // the last value stays: no further events, the position does not return to the control
    Rig<Plugin> rig;
    configure (rig, kClean);
    rig.set (ids::wahMode, (float) kWahMidi);
    rig.set (ids::wahPosition, 50.0f);
    OFX_CHECK (rig.proc.getMidiWahPosition() < 0.0f);
    rig.midi.addEvent (juce::MidiMessage::controllerEvent (1, 11, 127), 0);
    rig.run (whiteNoise (0.2));
    rig.midi.clear();
    rig.run (whiteNoise (0.5));
    OFX_CHECK (rig.proc.getWahPosition() > 0.95f);
    // another controller is ignored
    rig.midi.addEvent (juce::MidiMessage::controllerEvent (1, 7, 0), 0);
    rig.run (whiteNoise (0.2));
    OFX_CHECK_NEAR (rig.proc.getMidiWahPosition(), 1.0, 0.01);
}

OFX_TEST (auto_wah_follows_the_level)
{
    Rig<Plugin> rig;
    configure (rig, kClean);
    rig.set (ids::wahMode, (float) kWahAuto);
    rig.set (ids::wahSens, 70.0f);
    rig.run (ofxtest::sine (ofxtest::samples (0.5), 330.0, -50.0));
    const float quiet = rig.proc.getWahPosition();
    rig.run (ofxtest::sine (ofxtest::samples (0.3), 330.0, -10.0));
    const float loud = rig.proc.getWahPosition();
    std::printf ("    auto wah position: -50 dBFS %.2f, -10 dBFS %.2f\n", quiet, loud);
    OFX_CHECK (loud > quiet + 0.3f);
}

OFX_TEST (pedals_and_compressor)
{
    auto levelOf = [] (const std::function<void (Rig<Plugin>&)>& setup, double inDb, double f = 1000.0)
    {
        Rig<Plugin> rig;
        configure (rig, kClean);
        rig.set (ids::gain, 1.0f);
        rig.set (ids::sag, 0.0f);
        setup (rig);
        const auto in = ofxtest::sine (ofxtest::samples (1.0), f, inDb);
        const auto out = rig.run (in);
        return std::make_pair (ofxtest::rmsDb (out.l, tailStart (out.l, 0.3)), thdPercent (out.l, f, 200));
    };
    const auto off = levelOf ([] (Rig<Plugin>&) {}, -50.0);
    const auto boost = levelOf ([] (Rig<Plugin>& r) { r.set (ids::pedal, (float) kPedalBoost); r.set (ids::pedalDrive, 100.0f); }, -50.0);
    std::printf ("    Boost at full drive: %+.1f dB (target +18)\n", boost.first - off.first);
    OFX_CHECK_NEAR (boost.first - off.first, 18.0, 1.5);

    const auto offHot = levelOf ([] (Rig<Plugin>&) {}, -22.0);
    for (int p : { (int) kPedalOverdrive, (int) kPedalFuzz })
    {
        const auto lo = levelOf ([p] (Rig<Plugin>& r) { r.set (ids::pedal, (float) p); r.set (ids::pedalDrive, 10.0f); }, -22.0);
        const auto hi = levelOf ([p] (Rig<Plugin>& r) { r.set (ids::pedal, (float) p); r.set (ids::pedalDrive, 90.0f); }, -22.0);
        std::printf ("    %s: THD off %.2f %%, drive 10 %.2f %%, drive 90 %.2f %%; level %.1f / %.1f / %.1f dBFS\n", p == kPedalFuzz ? "Fuzz" : "Overdrive", offHot.second,
                     lo.second, hi.second, offHot.first, lo.first, hi.first);
        OFX_CHECK (hi.second > lo.second + 5.0);
        OFX_CHECK (hi.second > offHot.second + 10.0);
    }

    // pedal level knob
    const auto l0 = levelOf ([] (Rig<Plugin>& r) { r.set (ids::pedal, (float) kPedalBoost); r.set (ids::pedalDrive, 20.0f); r.set (ids::pedalLevel, 0.0f); }, -50.0);
    const auto l6 = levelOf ([] (Rig<Plugin>& r) { r.set (ids::pedal, (float) kPedalBoost); r.set (ids::pedalDrive, 20.0f); r.set (ids::pedalLevel, 6.0f); }, -50.0);
    OFX_CHECK_NEAR (l6.first - l0.first, 6.0, 0.3);

    // compressor: a 20 dB step of the input becomes a smaller step of the output
    auto step = [&] (bool comp)
    {
        auto lo = levelOf ([comp] (Rig<Plugin>& r) { r.set (ids::compOn, comp ? 1.0f : 0.0f); r.set (ids::compAmount, 100.0f); }, -42.0);
        auto hi = levelOf ([comp] (Rig<Plugin>& r) { r.set (ids::compOn, comp ? 1.0f : 0.0f); r.set (ids::compAmount, 100.0f); }, -22.0);
        return hi.first - lo.first;
    };
    const double sOff = step (false), sOn = step (true);
    std::printf ("    compressor: 20 dB input step gives %.1f dB without, %.1f dB with the compressor at 100 %%\n", sOff, sOn);
    OFX_CHECK (sOff > 18.5);
    OFX_CHECK (sOn < sOff - 3.0);
}

OFX_TEST (tuner_reads_the_pitch_and_mutes)
{
    for (double hz : { 82.41, 110.0, 196.0, 329.63 })
    {
        Rig<Plugin> rig;
        configure (rig, kCrunch);
        rig.set (ids::tunerOn, 1.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.0), hz, -20.0);
        const auto out = rig.run (in);
        const auto r = rig.proc.getTunerReading();
        const double cents = 1200.0 * std::log2 (r.hz / hz);
        std::printf ("    tuner at %.2f Hz: reads %.2f Hz (%.2f cents), voiced %d; output peak %.1f dBFS\n", hz, (double) r.hz, cents, (int) r.voiced,
                     ofxtest::peakDbTail (out.l, 0.3));
        OFX_CHECK (r.voiced);
        OFX_CHECK (std::abs (cents) < 2.0);
        OFX_CHECK (ofxtest::peakDbTail (out.l, 0.3) < -100.0);
    }
    // plucked guitar (harmonics)
    Rig<Plugin> rig;
    rig.set (ids::tunerOn, 1.0f);
    const auto out = rig.run (pluckedGuitar (0.45, -12.0));
    const auto r = rig.proc.getTunerReading();
    std::printf ("    tuner on a plucked 82.41 Hz string: %.2f Hz\n", (double) r.hz);
    OFX_CHECK (std::abs (1200.0 * std::log2 (r.hz / 82.41)) < 5.0);
    (void) out;
    // off again: sound comes back, the reading is cleared
    rig.set (ids::tunerOn, 0.0f);
    const auto back = rig.run (ofxtest::sine (ofxtest::samples (0.6), 220.0, -12.0));
    OFX_CHECK (ofxtest::rmsDb (back.l, tailStart (back.l, 0.2)) > -30.0);
    OFX_CHECK (rig.proc.getTunerReading().hz == 0.0f);
}

OFX_TEST (channels_have_similar_output_level)
{
    const auto in = pluckedGuitar (3.0, -12.0);
    const double inRms = ofxtest::rmsDb (in, (size_t) ofxtest::samples (0.1));
    double lo = 1000.0, hi = -1000.0;
    std::printf ("    plucked guitar input RMS %.1f dBFS\n", inRms);
    for (int ch = 0; ch < kNumChannels; ++ch)
    {
        Rig<Plugin> rig; // everything at its default (cabinet Closed 4x12)
        rig.set (ids::channel, (float) ch);
        const auto out = rig.run (in);
        const double r = ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.1));
        std::printf ("    %-6s output RMS %.1f dBFS (%+.1f dB against the input)\n", kChannelNames[ch], r, r - inRms);
        lo = std::min (lo, r);
        hi = std::max (hi, r);
        OFX_CHECK (std::abs (r - inRms) < 4.0);
    }
    std::printf ("    spread between the channels %.1f dB\n", hi - lo);
    OFX_CHECK (hi - lo <= 3.0);
}

// ================================================================================================ housekeeping
OFX_TEST (defaults_and_presets)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::channel), (float) kCrunch));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::cabinet), (float) kCabClosed4x12));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::quality), (float) kQuality4x));
    for (const char* id : { ids::gain, ids::bass, ids::mid, ids::treble, ids::presence, ids::master })
        OFX_CHECK (ofxtest::paramNear (rig.get (id), 5.0f));
    OFX_CHECK_NEAR (rig.get (ids::sag), 30.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::micPosition), 35.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::micDistance), 15.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::gateThreshold), -60.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::compAmount), 40.0, 1.0e-3);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::gateOn), 0.0f) && ofxtest::paramNear (rig.get (ids::compOn), 0.0f) && ofxtest::paramNear (rig.get (ids::tunerOn), 0.0f));
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 12);
    // presets never touch the tuner
    rig.set (ids::tunerOn, 1.0f);
    OFX_CHECK (rig.proc.getPresets().loadPreset (3));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::tunerOn), 1.0f));
    OFX_CHECK (rig.proc.acceptsMidi());
}

OFX_TEST (processing_cost_information)
{
    const auto in = pluckedGuitar (2.0, -12.0);
    for (int q = 0; q < kNumQualities; ++q)
    {
        Rig<Plugin> rig;
        configure (rig, kLead, kCabClosed4x12, q);
        rig.set (ids::pedal, (float) kPedalOverdrive);
        rig.set (ids::compOn, 1.0f);
        rig.set (ids::wahMode, (float) kWahAuto);
        rig.set (ids::gateOn, 1.0f);
        const auto t0 = std::chrono::steady_clock::now();
        rig.run (in, 512);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("    quality %dx: %.1f %% of one core (%.3f s for 2 s of audio, all blocks on)\n", 2 << q, 100.0 * sec / 2.0, sec);
    }
}

// ================================================================================================ generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency_generic)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> (
        [] (Rig<Plugin>& rig)
        {
            configure (rig, kClean, kCabOff);
            rig.set (ids::gain, 0.0f);
            rig.set (ids::sag, 0.0f);
        },
        (int) std::ceil (ofxtest::sampleRate() * 70.0e-6)); // the band limits of the head shift the peak by about 70 microseconds at most
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::amp::AmpProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::amp::AmpProcessor>(); }
