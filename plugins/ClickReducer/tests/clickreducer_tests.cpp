// Click Reducer tests: shared checks plus click/crackle/pop removal and transparency on clean material.
#include <ofx/test/ProcessorTests.h>

#include <chrono>
#include <cstdio>
#include <random>

#include <ClickReducerEditor.h>
#include <ClickReducerIds.h>
#include <ClickReducerProcessor.h>

using namespace ofx::clickreducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ClickReducerProcessor;

Signal shifted (const Signal& s, int latency)
{
    Signal o (s.size() > (size_t) latency ? s.size() - (size_t) latency : 0);
    for (size_t i = 0; i < o.size(); ++i)
        o[i] = s[i + (size_t) latency];
    return o;
}

bool inZone (size_t i, const std::vector<int>& pos, int halfWidth)
{
    for (int p : pos)
        if ((long long) i >= (long long) p - halfWidth && (long long) i <= (long long) p + halfWidth)
            return true;
    return false;
}

// Peak |out - clean| inside the zones around `pos`.
double zonePeakError (const Signal& o, const Signal& clean, const std::vector<int>& pos, int halfWidth)
{
    double e = 0.0;
    for (size_t i = 0; i < o.size(); ++i)
        if (inZone (i, pos, halfWidth))
            e = std::max (e, (double) std::abs (o[i] - clean[i]));
    return e;
}

double nullOutside (const Signal& o, const Signal& clean, const std::vector<int>& pos, int halfWidth, size_t from)
{
    Signal a, b;
    for (size_t i = from; i < o.size(); ++i)
        if (! inZone (i, pos, halfWidth))
        {
            a.push_back (o[i]);
            b.push_back (clean[i]);
        }
    return ofxtest::nullDb (a, b);
}

// Programme-like clean material: 8 harmonics with slow glide and vibrato, smooth envelope, light noise.
Signal programme (int n)
{
    Signal s ((size_t) n);
    const auto nz = ofxtest::noise (n, 0.003f, 7);
    const double fs = ofxtest::sampleRate();
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const double f0 = 196.0 * (1.0 + 0.05 * t) * (1.0 + 0.004 * std::sin (2.0 * ofxtest::kTestPi * 5.5 * t));
        ph += 2.0 * ofxtest::kTestPi * f0 / fs;
        double v = 0.0;
        for (int h = 1; h <= 8; ++h)
            v += std::sin (h * ph) / h;
        const double env = 0.12 * std::pow (std::sin (ofxtest::kTestPi * std::min (1.0, t / 0.05) * 0.5), 2.0);
        s[(size_t) i] = (float) (env * v) + nz[(size_t) i];
    }
    return s;
}

// Drains the editor-side FIFO into a vector.
std::vector<Column> drainColumns (Plugin& p)
{
    std::vector<Column> v;
    Column c;
    while (p.getColumnFifo().pop (c))
        v.push_back (c);
    return v;
}

int colLenOf() { return std::max (1, (int) std::lround (kColumnSeconds * ofxtest::sampleRate())); }

// Gaussian noise floor with ticks every ~40 ms and a few 20 ms thumps.
Signal noisyMaterial (int n)
{
    Signal s ((size_t) n);
    std::mt19937 rng (11);
    ofxtest::PortableGauss gauss (0.0, 0.02); // the same material on every system
    for (auto& v : s)
        v = (float) gauss (rng);
    for (int p = ofxtest::samples (0.15), k = 0; p < n - 100; p += ofxtest::samples (0.04) + 13 * (k++ % 5))
    {
        s[(size_t) p] += 0.4f;
        s[(size_t) p + 1] -= 0.3f;
    }
    const int len = ofxtest::samples (0.02);
    for (int st = ofxtest::samples (0.4); st < n - len - 10; st += ofxtest::samples (0.5))
        for (int i = 0; i < len; ++i)
            s[(size_t) (st + i)] += (float) (0.25 * std::pow (std::sin (ofxtest::kTestPi * i / len), 2.0));
    return s;
}


// Gaussian noise floor with damped 3 kHz bursts (0.4 ms decay) of varying size every ~40 ms: their residual dies
// away slowly, so the extent of the repair depends on the hysteresis.
Signal ringingMaterial (int n)
{
    Signal s ((size_t) n);
    std::mt19937 rng (5);
    ofxtest::PortableGauss gauss (0.0, 0.02); // the same material on every system
    for (auto& v : s)
        v = (float) gauss (rng);
    const double fs = ofxtest::sampleRate();
    int k = 0;
    for (int p = ofxtest::samples (0.15); p < n - ofxtest::samples (0.01); p += ofxtest::samples (0.04) + 11 * (k % 7), ++k)
    {
        const double amp = 0.05 + 0.12 * (k % 5);
        for (int i = 0; i < ofxtest::samples (0.003); ++i)
        {
            const double t = i / fs;
            s[(size_t) (p + i)] += (float) (amp * std::exp (-t / 0.0004) * std::sin (2.0 * ofxtest::kTestPi * 3000.0 * t));
        }
    }
    return s;
}

} // namespace

OFX_TEST (threshold_ranges_and_old_state)
{
    Rig<Plugin> rig;
    const struct
    {
        const char* id;
        float def;
    } thr[] = { { ids::popThr, 18.0f }, { ids::clickThr, 20.0f }, { ids::crackleThr, 14.0f } };
    for (const auto& t : thr)
    {
        auto* prm = dynamic_cast<juce::RangedAudioParameter*> (rig.proc.getState().getParameter (t.id));
        OFX_CHECK (prm != nullptr);
        if (prm == nullptr)
            continue;
        const auto r = prm->getNormalisableRange();
        OFX_CHECK (ofxtest::paramNear (r.start, -50.0) && ofxtest::paramNear (r.end, 50.0) && ofxtest::paramNear (r.interval, 0.5));
        OFX_CHECK (ofxtest::paramNear (rig.get (t.id), t.def));
        // values of old sessions (6..40) are real units and survive a state round trip unchanged
        for (float v : { 6.0f, 12.5f, 25.0f, 40.0f, -50.0f, 50.0f })
        {
            rig.set (t.id, v);
            juce::MemoryBlock mb;
            rig.proc.getStateInformation (mb);
            Rig<Plugin> other;
            other.proc.setStateInformation (mb.getData(), (int) mb.getSize());
            OFX_CHECK (ofxtest::paramNear (other.get (t.id), v));
        }
    }
    // an out-of-range stored value is clamped on load
    rig.set (ids::clickThr, 50.0f);
    juce::MemoryBlock mb;
    rig.proc.getStateInformation (mb);
    auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    OFX_CHECK (xml != nullptr);
    if (xml != nullptr)
    {
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (e->getStringAttribute ("id") == ids::clickThr)
                e->setAttribute ("value", 99.0);
        juce::MemoryBlock mb2;
        juce::AudioProcessor::copyXmlToBinary (*xml, mb2);
        Rig<Plugin> other;
        other.proc.setStateInformation (mb2.getData(), (int) mb2.getSize());
        OFX_CHECK (ofxtest::paramNear (other.get (ids::clickThr), 50.0f));
    }
}

OFX_TEST (effective_threshold_curve)
{
    OFX_CHECK (effectiveThreshold (18.0) == 18.0 && effectiveThreshold (12.0) == 12.0 && effectiveThreshold (50.0) == 50.0);
    OFX_CHECK (effectivePopThreshold (18.0) == 18.0 && effectivePopThreshold (12.0) == 12.0);
    OFX_CHECK (effectiveThreshold (-50.0) > 1.0 && effectiveThreshold (-50.0) < 3.0); // click / crackle reach about +2 dB
    OFX_CHECK (effectivePopThreshold (-50.0) > 4.0 && effectivePopThreshold (-50.0) < 7.0); // pop stays gentler
    double prev = -1.0e9, prevP = -1.0e9;
    for (double t = -50.0; t <= 50.0; t += 0.5)
    {
        const double e = effectiveThreshold (t), ep = effectivePopThreshold (t);
        OFX_CHECK (e > prev && ep > prevP && std::isfinite (e) && std::isfinite (ep));
        prev = e;
        prevP = ep;
    }
    // C1 at 12 dB: the slope just below equals the slope above (1)
    OFX_CHECK (std::abs ((effectiveThreshold (12.0) - effectiveThreshold (11.99)) / 0.01 - 1.0) < 0.01);
    OFX_CHECK (std::abs ((effectivePopThreshold (12.0) - effectivePopThreshold (11.99)) / 0.01 - 1.0) < 0.01);
    // every 10 dB step of the knob between +10 and -50 moves the effective threshold audibly (>= 0.4 dB)
    for (double t = 10.0; t > -50.0; t -= 10.0)
        OFX_CHECK (effectiveThreshold (t) - effectiveThreshold (t - 10.0) >= 0.4);
}

OFX_TEST (columns_follow_clicks)
{
    const int n = ofxtest::samples (1.2);
    auto in = ofxtest::sine (n, 1000.0, -20.0);
    std::vector<int> pos;
    for (int k = 2; k <= 9; ++k)
    {
        const int p = k * ofxtest::samples (0.1) + 3 * k;
        pos.push_back (p);
        in[(size_t) p] += 0.5f;
        in[(size_t) p + 1] -= 0.4f;
        in[(size_t) p + 2] += 0.3f;
    }
    Rig<Plugin> rig;
    rig.proc.getColumnFifo().setReaderActive (true);
    rig.run (in);
    const auto cols = drainColumns (rig.proc);
    const int cl = colLenOf();
    OFX_CHECK ((int) cols.size() >= (n - rig.proc.getLatencySamples()) / cl - 2);
    int total = 0;
    std::vector<int> hit;
    for (size_t c = 0; c < cols.size(); ++c)
    {
        if ((int) c < ofxtest::samples (0.1) / cl) // start-up of the detector on the abrupt sine onset
            continue;
        total += cols[c].clickCount;
        if (cols[c].clickCount > 0)
            hit.push_back ((int) c);
        OFX_CHECK (ofxtest::paramNear (cols[c].clickThr, 20.0) && ofxtest::paramNear (cols[c].popThr, 18.0) && ofxtest::paramNear (cols[c].crackleThr, 14.0));
    }
    OFX_CHECK (total == (int) pos.size());
    OFX_CHECK (hit.size() == pos.size());
    for (size_t k = 0; k < pos.size() && k < hit.size(); ++k)
    {
        const int expected = pos[k] / cl;
        OFX_CHECK (std::abs (hit[k] - expected) <= 1);
        const auto& c = cols[(size_t) hit[k]];
        OFX_CHECK (c.removed > 0.3f);               // the removed part is the click
        OFX_CHECK (c.inMax > 0.4f && c.outMax < 0.2f); // input has it, output does not
        OFX_CHECK (c.clickLevel > 20.0f);
    }
    // a quiet column has a low level and no removal
    OFX_CHECK (cols[(size_t) (ofxtest::samples (0.15) / cl)].removed < 1.0e-3f);
}

OFX_TEST (graph_data_does_not_change_audio)
{
    const auto in = noisyMaterial (ofxtest::samples (1.5));
    for (int mode = 0; mode < 2; ++mode)
    {
        Rig<Plugin> a, b;
        for (auto* r : { &a, &b })
        {
            r->set (ids::popOn, 1.0f);
            r->set (ids::crackleOn, mode == 0 ? 1.0f : 0.0f);
        }
        b.proc.getColumnFifo().setReaderActive (true);
        const auto ya = a.run (in), yb = b.run (in);
        OFX_CHECK (ya.l == yb.l && ya.r == yb.r);
        OFX_CHECK (! drainColumns (b.proc).empty());
        OFX_CHECK (drainColumns (a.proc).empty()); // closed GUI: nothing stored
    }
}

OFX_TEST (fifo_overflow_is_safe)
{
    ColumnFifo f;
    f.setReaderActive (true);
    int pushed = 0;
    for (int i = 0; i < 5000; ++i)
    {
        Column c;
        c.removed = (float) i;
        pushed += f.push (c) ? 1 : 0;
    }
    OFX_CHECK (pushed == (int) ColumnFifo::kCapacity);
    Column c;
    int k = 0;
    while (f.pop (c))
        OFX_CHECK (c.removed == (float) k++);
    OFX_CHECK (k == pushed);
    // a long run without a reader draining must not hurt
    Rig<Plugin> rig;
    rig.proc.getColumnFifo().setReaderActive (true);
    rig.run (noisyMaterial (ofxtest::samples (12.0)));
    OFX_CHECK (drainColumns (rig.proc).size() <= ColumnFifo::kCapacity);
}

// CPU checks: the best of three runs, so that the other tests running at the same time count less.
// 32-bit x86 code is slower (half the registers): the same settings measured 9.6 % of a core in the
// 64-bit build and 21.6 % in the 32-bit one, so the 32-bit builds get twice the budget.
template <typename RigT>
double bestLoad (RigT& rig, const Signal& in, double seconds)
{
    double best = 1.0e9;
    for (int run = 0; run < 3; ++run)
    {
        const auto t0 = std::chrono::steady_clock::now();
        rig.run (in);
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    return best / seconds;
}

constexpr double cpuBudget (double load64) { return sizeof (void*) == 4 ? 2.0 * load64 : load64; }

OFX_TEST (low_thresholds_monotonic_finite_and_cheap)
{
    const int n = ofxtest::samples (3.0);
    const auto in = noisyMaterial (n);
    const double inPeak = ofxtest::peakDb (in);
    const struct
    {
        const char* on;
        const char* thr;
        const char* name;
    } sec[] = { { ids::clickOn, ids::clickThr, "click" }, { ids::crackleOn, ids::crackleThr, "crackle" },
                { ids::popOn, ids::popThr, "pop" } };
    for (const auto& s : sec)
    {
        long long prev = -1;
        std::printf ("%s repairs:", s.name);
        for (float t : { 50.0f, 40.0f, 30.0f, 20.0f, 14.0f, 10.0f, 5.0f, 0.0f, -10.0f, -20.0f, -35.0f, -50.0f })
        {
            Rig<Plugin> rig;
            rig.set (ids::clickOn, 0.0f);
            rig.set (s.on, 1.0f);
            rig.set (s.thr, t);
            rig.proc.getColumnFifo().setReaderActive (true);
            const auto y = rig.run (in);
            long long cnt = 0;
            for (const auto& c : drainColumns (rig.proc))
                cnt += c.popCount + c.clickCount + c.crackleCount;
            std::printf (" %g:%lld", (double) t, cnt);
            OFX_CHECK (ofxtest::peakDb (y.l) <= inPeak + 1.0 && ofxtest::peakDb (y.r) <= inPeak + 1.0);
            for (float v : y.l)
                OFX_CHECK (std::isfinite (v));
            OFX_CHECK (prev < 0 || (double) cnt >= 0.9 * (double) prev - 3.0); // lower threshold: no fewer repairs
            prev = cnt;
        }
        std::printf ("\n");
    }
    // CPU with all three sections at -50 dB, stereo
    if (ofxtest::skipCpuCheck())
        return;
    Rig<Plugin> rig;
    for (auto* id : { ids::popThr, ids::clickThr, ids::crackleThr })
        rig.set (id, -50.0f);
    rig.set (ids::popOn, 1.0f);
    rig.set (ids::clickOn, 1.0f);
    rig.set (ids::crackleOn, 1.0f);
    const double load = bestLoad (rig, in, 3.0);
    std::printf ("cpu at -50 dB, all three: %.1f %% of a core at %.0f Hz stereo (best of 3)\n", 100.0 * load,
                 ofxtest::sampleRate());
    OFX_CHECK (load < cpuBudget (0.25));
}

// Fraction of samples the plugin changed (output compared with the delayed input).
double timeTouched (const Signal& in, const Signal& out, int latency)
{
    size_t k = 0, tot = 0;
    for (size_t i = (size_t) ofxtest::samples (0.1); i + (size_t) latency < out.size() && i < in.size(); ++i, ++tot)
        k += ofxtest::sampleNear (out[i + (size_t) latency], in[i]) ? 0 : 1;
    return tot > 0 ? (double) k / (double) tot : 0.0;
}

OFX_TEST (sensitivity_always_widens_repairs)
{
    const auto in = ringingMaterial (ofxtest::samples (3.0));
    for (const char* on : { ids::clickOn, ids::crackleOn })
    {
        const char* thrId = on == ids::clickOn ? ids::clickThr : ids::crackleThr;
        const char* sensId = on == ids::clickOn ? ids::clickSens : ids::crackleSens;
        std::printf ("%s time touched (sens 0/50/100):", on);
        // (crackle regions beyond 0.25 ms are rejected above 12 dB, so there more sensitivity can only reject more)
        for (float t : { 20.0f, 10.0f, 0.0f, -50.0f })
        {
            if (on == ids::crackleOn && t >= 12.0f)
                continue;
            double v[3];
            int k = 0;
            for (float sens : { 0.0f, 50.0f, 100.0f })
            {
                Rig<Plugin> rig;
                rig.set (ids::clickOn, on == ids::clickOn ? 1.0f : 0.0f);
                rig.set (on, 1.0f);
                rig.set (thrId, t);
                rig.set (sensId, sens);
                v[k++] = timeTouched (in, rig.run (in).l, rig.proc.getLatencySamples());
            }
            std::printf (" [%g] %.4f %.4f %.4f", (double) t, v[0], v[1], v[2]);
            OFX_CHECK (v[1] > v[0] && v[2] > v[1]);
        }
        std::printf ("\n");
    }
}

OFX_TEST (low_threshold_cuts_long_regions_in_pieces)
{
    // a 4 ms noise burst on a sine: longer than the 2.55 ms default limit. Above 12 dB it is left alone (music),
    // at a low threshold it is repaired piece by piece.
    const int n = ofxtest::samples (0.8);
    auto in = ofxtest::sine (n, 220.0, -20.0);
    const auto nz = ofxtest::noise (n, 0.25f, 5);
    const int st = ofxtest::samples (0.4), len = ofxtest::samples (0.004);
    for (int i = 0; i < len; ++i)
        in[(size_t) (st + i)] += nz[(size_t) (st + i)];
    double kept[2];
    int k = 0;
    for (float t : { 20.0f, -30.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::clickThr, t);
        rig.set (ids::clickSens, 80.0f);
        const auto o = rig.run (in).l;
        const int L = rig.proc.getLatencySamples();
        double e = 0.0;
        for (int i = st; i < st + len; ++i)
            e += std::pow (o[(size_t) (i + L)], 2.0);
        kept[k++] = e;
        for (float v : o)
            OFX_CHECK (std::isfinite (v));
    }
    std::printf ("burst energy kept: %.3f at 20 dB, %.3f at -30 dB\n", kept[0], kept[1]);
    OFX_CHECK (kept[1] < 0.7 * kept[0]);
}

OFX_TEST (click_takes_what_crackle_would_repeat)
{
    const int n = ofxtest::samples (1.0);
    auto in = ofxtest::sine (n, 1000.0, -20.0);
    for (int k = 2; k <= 8; ++k)
    {
        const int p = k * ofxtest::samples (0.1) + 3 * k;
        in[(size_t) p] += 0.5f;
        in[(size_t) p + 1] -= 0.4f;
    }
    long long cnt[2][2] = {};
    for (int both = 0; both < 2; ++both)
    {
        Rig<Plugin> rig;
        rig.set (ids::crackleOn, both ? 1.0f : 0.0f);
        rig.set (ids::crackleThr, 20.0f);
        rig.proc.getColumnFifo().setReaderActive (true);
        rig.run (in);
        const auto cols = drainColumns (rig.proc);
        for (size_t k = (size_t) (ofxtest::samples (0.1) / colLenOf()); k < cols.size(); ++k) // after the detector start-up
        {
            cnt[both][0] += cols[k].clickCount;
            cnt[both][1] += cols[k].crackleCount;
        }
    }
    std::printf ("click only: %lld clicks; click+crackle: %lld clicks %lld crackles\n", cnt[0][0], cnt[1][0], cnt[1][1]);
    OFX_CHECK (cnt[0][0] == 7 && cnt[1][0] == 7);
    OFX_CHECK (cnt[1][1] == 0); // not repaired or counted a second time
}

OFX_TEST (pop_at_minus_50_keeps_bass_notes)
{
    const int n = ofxtest::samples (2.0);
    Signal in ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / ofxtest::sampleRate();
        const double note = std::fmod (t, 0.5);
        const double env = std::pow (std::sin (ofxtest::kTestPi * std::min (1.0, note / 0.01) * 0.5), 2.0) * std::exp (-4.0 * note);
        in[(size_t) i] = (float) (0.4 * env * std::sin (2.0 * ofxtest::kTestPi * (55.0 + 10.0 * std::floor (t / 0.5)) * t));
    }
    Rig<Plugin> rig;
    rig.set (ids::clickOn, 0.0f);
    rig.set (ids::popOn, 1.0f);
    rig.set (ids::popThr, -50.0f);
    rig.set (ids::popSens, 100.0f);
    const auto o = shifted (rig.run (in).l, rig.proc.getLatencySamples());
    const Signal c (in.begin(), in.begin() + (long) o.size());
    Signal a (o.begin() + ofxtest::samples (0.1), o.end()), b (c.begin() + ofxtest::samples (0.1), c.end());
    std::printf ("bass notes with pop at -50 dB: null %.1f dB\n", ofxtest::nullDb (a, b));
    OFX_CHECK (ofxtest::nullDb (a, b) <= -20.0);
}

OFX_TEST (double_pass_is_two_instances_in_series)
{
    const int n = ofxtest::samples (1.5);
    const auto in = noisyMaterial (n);
    const struct
    {
        const char* on;
        const char* dbl;
    } sec[] = { { ids::clickOn, ids::clickDouble }, { ids::crackleOn, ids::crackleDouble }, { ids::popOn, ids::popDouble } };
    for (int mode = 0; mode < 4; ++mode)
    {
        auto setup = [&] (Rig<Plugin>& r) {
            r.set (ids::clickThr, 0.0f);
            r.set (ids::crackleThr, 4.0f);
            r.set (ids::popThr, 10.0f);
            r.set (ids::clickOn, 1.0f);
            r.set (ids::crackleOn, 1.0f);
            r.set (ids::popOn, 1.0f);
        };
        Rig<Plugin> dbl, a, b;
        setup (dbl);
        setup (a);
        setup (b);
        for (int s = 0; s < 3; ++s)
        {
            const bool d = mode == 3 ? true : s == mode;
            dbl.set (sec[s].dbl, d ? 1.0f : 0.0f);
            b.set (sec[s].on, d ? 1.0f : 0.0f); // the second instance runs only the doubled sections
        }
        const int L1 = a.proc.getLatencySamples() / 2;
        const auto yd = dbl.run (in).l;
        const auto ya = a.run (in).l;
        Signal bin (ya.begin() + L1, ya.end());
        bin.resize (ya.size(), 0.0f);
        const auto yb = b.run (bin).l;
        Signal x ((size_t) n - (size_t) ofxtest::samples (0.3)), y (x.size());
        for (size_t i = 0; i < x.size(); ++i)
        {
            x[i] = yd[i];
            y[i] = yb[i + (size_t) L1];
        }
        OFX_CHECK (ofxtest::nullDb (x, y) <= -100.0);
        // the doubled sections do more than the single pass
        Rig<Plugin> single;
        setup (single);
        const auto ys = single.run (in).l;
        double dd = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
            dd += std::pow (yd[i] - ys[i], 2.0);
        OFX_CHECK (dd > 0.0);
    }
}

OFX_TEST (double_pass_off_by_default_constant_latency_and_old_states)
{
    Rig<Plugin> rig;
    for (auto* id : { ids::popDouble, ids::clickDouble, ids::crackleDouble })
        OFX_CHECK (ofxtest::paramNear (rig.get (id), 0.0f));
    const int lat = rig.proc.getLatencySamples();
    OFX_CHECK (lat == 2 * (int) std::ceil (0.04 * ofxtest::sampleRate()));
    for (auto* id : { ids::popDouble, ids::clickDouble, ids::crackleDouble })
        rig.set (id, 1.0f);
    OFX_CHECK (rig.proc.getLatencySamples() == lat);
    // the switches are the last parameters of the layout
    auto& params = rig.proc.getParameters();
    OFX_CHECK (params.size() >= 3);
    // a state without the switches loads them as off, also when the instance had them on
    juce::MemoryBlock mb;
    rig.proc.getStateInformation (mb);
    auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    OFX_CHECK (xml != nullptr);
    if (xml != nullptr)
    {
        std::vector<juce::XmlElement*> drop;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = e->getStringAttribute ("id");
            if (id == ids::popDouble || id == ids::clickDouble || id == ids::crackleDouble)
                drop.push_back (e);
        }
        OFX_CHECK (drop.size() == 3);
        for (auto* e : drop)
            xml->removeChildElement (e, true);
        juce::MemoryBlock mb2;
        juce::AudioProcessor::copyXmlToBinary (*xml, mb2);
        rig.proc.setStateInformation (mb2.getData(), (int) mb2.getSize());
        for (auto* id : { ids::popDouble, ids::clickDouble, ids::crackleDouble })
            OFX_CHECK (ofxtest::paramNear (rig.get (id), 0.0f));
    }
}

OFX_TEST (extreme_settings_all_double_cheap_finite_and_bounded)
{
    const int n = ofxtest::samples (3.0);
    const auto in = noisyMaterial (n);
    Rig<Plugin> rig;
    for (auto* id : { ids::popThr, ids::clickThr, ids::crackleThr })
        rig.set (id, -50.0f);
    for (auto* id : { ids::popSens, ids::clickSens, ids::crackleSens })
        rig.set (id, 100.0f);
    for (auto* id : { ids::popOn, ids::clickOn, ids::crackleOn, ids::popDouble, ids::clickDouble, ids::crackleDouble })
        rig.set (id, 1.0f);
    const auto y = rig.run (in);
    OFX_CHECK (ofxtest::peakDb (y.l) <= ofxtest::peakDb (in) + 1.0 && ofxtest::peakDb (y.r) <= ofxtest::peakDb (in) + 1.0);
    for (float v : y.l)
        OFX_CHECK (std::isfinite (v));
    if (ofxtest::skipCpuCheck())
        return;
    const double load = bestLoad (rig, in, 3.0);
    std::printf ("cpu at -50 dB / 100 %%, all three doubled: %.1f %% of a core at %.0f Hz stereo (best of 3)\n",
                 100.0 * load, ofxtest::sampleRate());
    OFX_CHECK (load < cpuBudget (0.40));
}

OFX_TEST (editor_graph_snapshots)
{
    auto& t = ofx::core::Translations::get();
    Rig<Plugin> rig;
    rig.set (ids::popOn, 1.0f);
    rig.set (ids::clickOn, 1.0f);
    rig.set (ids::crackleOn, 1.0f);
    rig.set (ids::popThr, 8.0f);
    rig.set (ids::crackleThr, 6.0f);
    rig.set (ids::clickDouble, 1.0f);
    rig.set (ids::crackleDouble, 1.0f);
    const int n = ofxtest::samples (4.5);
    auto sig = programme (n);
    for (int p = ofxtest::samples (0.2), k = 0; p < n - 100; p += ofxtest::samples (0.19) + 31 * (k++ % 4))
    {
        sig[(size_t) p] += (k % 3 == 0 ? 0.35f : 0.12f);
        sig[(size_t) p + 1] -= 0.1f;
    }
    const int len = ofxtest::samples (0.02);
    for (int st : { ofxtest::samples (1.3), ofxtest::samples (3.1) })
        for (int i = 0; i < len; ++i)
            sig[(size_t) (st + i)] += (float) (0.2 * std::pow (std::sin (ofxtest::kTestPi * i / len), 2.0));
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
        auto& ed = dynamic_cast<ClickReducerEditor&> (*base);
        OFX_CHECK (ed.getWidth() >= 760 && ed.getHeight() >= 560);
        rig.run (sig);
        ed.refresh();
        OFX_CHECK (ed.getHistory().size() >= 700);
        // Freeze keeps the picture while audio goes on
        ed.getWaveView().getFreezeButton().setToggleState (true, juce::sendNotificationSync);
        const int before = ed.getHistory().size();
        const float firstRemoved = ed.getHistory().at (before - 1).removed;
        rig.run (programme (ofxtest::samples (0.5)));
        ed.refresh();
        OFX_CHECK (ed.getHistory().size() == before && ed.getHistory().at (before - 1).removed == firstRemoved);
        ed.getWaveView().getFreezeButton().setToggleState (false, juce::sendNotificationSync);
        const auto image = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
        OFX_CHECK (image.isValid());
        const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
        if (dir.isNotEmpty())
        {
            const auto file = juce::File (dir).getChildFile (language == ofx::Language::Italian ? "ClickReducer_graphs_it.png" : "ClickReducer_graphs_en.png");
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::FileOutputStream stream (file);
            if (stream.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, stream);
        }
    }
    t.setLanguage (ofx::Language::English, false);
}

OFX_TEST (clicks_removed_sine_untouched)
{
    const int n = ofxtest::samples (1.0);
    const auto clean = ofxtest::sine (n, 1000.0, -20.0);
    auto in = clean;
    std::vector<int> pos;
    for (int k = 2; k <= 8; ++k)
    {
        const int p = k * ofxtest::samples (0.1) + 3 * k;
        pos.push_back (p);
        in[(size_t) p] += 0.5f;
        in[(size_t) p + 1] -= 0.4f;
        in[(size_t) p + 2] += 0.3f;
    }
    Rig<Plugin> rig;
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    const auto o = shifted (out, L);
    const Signal c (clean.begin(), clean.begin() + (long) o.size());
    const double before = 0.5; // peak of in - clean
    const double after = zonePeakError (o, c, pos, 6);
    OFX_CHECK (20.0 * std::log10 (before / std::max (after, 1.0e-12)) >= 20.0);
    OFX_CHECK (nullOutside (o, c, pos, 40, (size_t) ofxtest::samples (0.1)) <= -60.0);
}

OFX_TEST (clean_sine_passes)
{
    Rig<Plugin> rig;
    const int n = ofxtest::samples (0.6);
    const auto in = ofxtest::sine (n, 440.0, -12.0);
    const auto o = shifted (rig.run (in).l, rig.proc.getLatencySamples());
    const Signal c (in.begin(), in.begin() + (long) o.size());
    Signal a (o.begin() + ofxtest::samples (0.1), o.end()), b (c.begin() + ofxtest::samples (0.1), c.end());
    OFX_CHECK (ofxtest::nullDb (a, b) <= -60.0);
}

OFX_TEST (clean_programme_passes_at_defaults)
{
    Rig<Plugin> rig;
    const auto in = programme (ofxtest::samples (1.5));
    const auto o = shifted (rig.run (in).l, rig.proc.getLatencySamples());
    const Signal c (in.begin(), in.begin() + (long) o.size());
    Signal a (o.begin() + ofxtest::samples (0.1), o.end()), b (c.begin() + ofxtest::samples (0.1), c.end());
    OFX_CHECK (ofxtest::nullDb (a, b) <= -60.0);
}

OFX_TEST (crackle_reduced)
{
    const int n = ofxtest::samples (1.0);
    const auto clean = ofxtest::sine (n, 1000.0, -20.0);
    auto in = clean;
    std::vector<int> pos;
    for (int p = ofxtest::samples (0.1); p < n - ofxtest::samples (0.1); p += ofxtest::samples (0.013) + 7)
    {
        pos.push_back (p);
        in[(size_t) p] += 0.03f;
    }
    Rig<Plugin> rig;
    rig.set (ids::crackleOn, 1.0f);
    const auto o = shifted (rig.run (in).l, rig.proc.getLatencySamples());
    const Signal c (clean.begin(), clean.begin() + (long) o.size());
    const double after = zonePeakError (o, c, pos, 3);
    OFX_CHECK (20.0 * std::log10 (0.03 / std::max (after, 1.0e-12)) >= 20.0);
}

OFX_TEST (pop_reduced)
{
    const int n = ofxtest::samples (1.0);
    const auto clean = ofxtest::sine (n, 1000.0, -20.0);
    auto in = clean;
    const int start = ofxtest::samples (0.3), len = ofxtest::samples (0.02);
    for (int i = 0; i < len; ++i)
        in[(size_t) (start + i)] += (float) (0.3 * std::pow (std::sin (ofxtest::kTestPi * i / len), 2.0));
    Rig<Plugin> rig;
    rig.set (ids::popOn, 1.0f);
    const auto o = shifted (rig.run (in).l, rig.proc.getLatencySamples());
    const Signal c (clean.begin(), clean.begin() + (long) o.size());
    std::vector<int> pos { start + len / 2 };
    const double after = zonePeakError (o, c, pos, len);
    OFX_CHECK (20.0 * std::log10 (0.3 / std::max (after, 1.0e-12)) >= 12.0);
}

OFX_TEST (removed_monitor_is_the_difference)
{
    const int n = ofxtest::samples (0.6);
    auto in = ofxtest::sine (n, 1000.0, -20.0);
    in[(size_t) ofxtest::samples (0.3)] += 0.5f;
    Rig<Plugin> a, b;
    b.set (ids::monitor, 1.0f);
    const auto yo = a.run (in).l, yr = b.run (in).l;
    const int L = a.proc.getLatencySamples();
    Signal sum (yo.size()), ref (yo.size());
    for (size_t i = 0; i < yo.size(); ++i)
    {
        sum[i] = yo[i] + yr[i];
        ref[i] = i >= (size_t) L ? in[i - (size_t) L] : 0.0f;
    }
    OFX_CHECK (ofxtest::nullDb (sum, ref) <= -100.0);
    OFX_CHECK (ofxtest::peakDb (yr) > -8.0); // the removed click (0.5 = -6 dB) is audible in the monitor
}

OFX_TEST (master_off_is_delayed_input)
{
    Rig<Plugin> rig;
    rig.set (ids::master, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.3f, 3);
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    Signal a (out.begin() + L, out.end()), b (in.begin(), in.end() - L);
    OFX_CHECK (ofxtest::nullDb (a, b) <= -120.0);
}

OFX_TEST (latency_matches_impulse)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::master, 0.0f); });
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::clickreducer::ClickReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::clickreducer::ClickReducerProcessor>(); }
