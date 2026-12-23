// OfficinaFX - minimal test harness (no third-party framework), header-only. GPLv3.
//
//   #include <ofx/test/OfxTest.h>
//   OFX_TEST (my_test) { OFX_CHECK (1 + 1 == 2); OFX_CHECK_NEAR (x, 0.5, 1e-6); }
//
// main() is supplied by libs/ofx_test (linked automatically by ofx_add_plugin_tests / the
// helper in cmake/OfxPlugin.cmake). The sample rate arrives as argv[1]: use ofxtest::sampleRate().
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace ofxtest
{
// ---------------------------------------------------------------- registry and reporting
inline int& failureCount()
{
    static int n = 0;
    return n;
}

inline void report (bool ok, const char* expr, const char* file, int line, const std::string& detail = {})
{
    if (ok)
        return;
    ++failureCount();
    std::printf ("    FAIL %s:%d  %s %s\n", file, line, expr, detail.c_str());
}

struct TestCase
{
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar
{
    Registrar (const char* name, std::function<void()> fn) { registry().push_back ({ name, std::move (fn) }); }
};

inline int runAll()
{
    int failedTests = 0;
    for (auto& t : registry())
    {
        const int before = failureCount();
        std::printf ("[ RUN  ] %s\n", t.name);
        t.fn();
        const bool ok = failureCount() == before;
        std::printf ("[ %s ] %s\n", ok ? " OK " : "FAIL", t.name);
        if (! ok)
            ++failedTests;
    }
    std::printf ("%d test(s) failed out of %d\n", failedTests, (int) registry().size());
    return failedTests == 0 ? 0 : 1;
}

/** Sample rate of this run (argv[1] of the test executable, default 44100). */
inline double& sampleRateRef()
{
    static double fs = 44100.0;
    return fs;
}
inline double sampleRate() { return sampleRateRef(); }

/** False on GitHub Actions: its shared machines make CPU-load measurements meaningless, so the
    tests that time the processing skip that part there (and print that they did). */
inline bool cpuChecksEnabled()
{
    const char* ci = std::getenv ("GITHUB_ACTIONS");
    return ci == nullptr || std::string (ci) != "true";
}

/** Prints the skip note for a CPU measurement; returns true when the measurement must be skipped. */
inline bool skipCpuCheck()
{
    if (cpuChecksEnabled())
        return false;
    std::printf ("    cpu: skipped on GitHub Actions\n");
    return true;
}

/** Number of samples in `seconds` at the current sample rate. */
inline int samples (double seconds) { return (int) (seconds * sampleRate()); }

// ---------------------------------------------------------------- signals
using Signal = std::vector<float>;

inline constexpr double kTestPi = 3.14159265358979323846;

inline double fromDb (double db) { return std::pow (10.0, db / 20.0); }

inline double toDb (double linear) { return linear <= 1.0e-12 ? -240.0 : 20.0 * std::log10 (linear); }

/** Sine with the given peak level in dB. */
inline Signal sine (int n, double freq, double peakDb = 0.0, double fs = sampleRate(), double phase = 0.0)
{
    Signal s ((size_t) n);
    const double amp = fromDb (peakDb);
    for (int i = 0; i < n; ++i)
        s[(size_t) i] = (float) (amp * std::sin (2.0 * kTestPi * freq * i / fs + phase));
    return s;
}

/** Gaussian numbers that are the same with every compiler. std::normal_distribution is not: each
    standard library has its own algorithm, so the same seed gives different test material on Linux
    (libstdc++) than on Windows (MSVC) and macOS (libc++). This is the polar method in the order
    libc++ and MSVC use (the first of each pair is returned first), on mt19937, whose output is fixed
    by the standard. */
class PortableGauss
{
public:
    PortableGauss (double mean, double stddev) : mu (mean), sigma (stddev) {}

    template <typename Rng>
    double operator() (Rng& rng)
    {
        if (hasSaved)
        {
            hasSaved = false;
            return saved * sigma + mu;
        }
        double u, v, s;
        do
        {
            u = 2.0 * canonical (rng) - 1.0;
            v = 2.0 * canonical (rng) - 1.0;
            s = u * u + v * v;
        } while (s > 1.0 || s == 0.0);
        const double f = std::sqrt (-2.0 * std::log (s) / s);
        saved = v * f;
        hasSaved = true;
        return u * f * sigma + mu;
    }

private:
    template <typename Rng>
    static double canonical (Rng& rng)
    {
        return (double) (std::uint32_t) rng() * (1.0 / 4294967296.0); // [0, 1)
    }

    double mu, sigma, saved = 0.0;
    bool hasSaved = false;
};

/** White noise, uniform in [-amp, amp]. */
inline Signal noise (int n, float amp = 0.5f, unsigned seed = 1)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    Signal s ((size_t) n);
    for (auto& v : s)
        v = amp * d (rng);
    return s;
}

inline Signal impulse (int n, int position = 0, float amp = 1.0f)
{
    Signal s ((size_t) n, 0.0f);
    if (position >= 0 && position < n)
        s[(size_t) position] = amp;
    return s;
}

inline Signal silence (int n) { return Signal ((size_t) n, 0.0f); }
inline Signal constant (int n, float v) { return Signal ((size_t) n, v); }

/** Signal made only of denormal floats (alternating sign). */
inline Signal denormal (int n)
{
    Signal s ((size_t) n);
    for (int i = 0; i < n; ++i)
        s[(size_t) i] = (i & 1) ? -1.0e-40f : 1.0e-40f;
    return s;
}

inline Signal concat (std::initializer_list<Signal> parts)
{
    Signal out;
    for (const auto& p : parts)
        out.insert (out.end(), p.begin(), p.end());
    return out;
}

// ---------------------------------------------------------------- measurements
inline double peakLinear (const Signal& s, size_t from = 0, size_t to = (size_t) -1)
{
    float p = 0.0f;
    for (size_t i = from; i < std::min (to, s.size()); ++i)
        p = std::max (p, std::abs (s[i]));
    return (double) p;
}

inline double peakDb (const Signal& s, size_t from = 0, size_t to = (size_t) -1) { return toDb (peakLinear (s, from, to)); }

/** Peak level (dB) of the last `seconds` of the signal. */
inline double peakDbTail (const Signal& s, double seconds)
{
    const size_t len = std::min (s.size(), (size_t) (seconds * sampleRate()));
    return peakDb (s, s.size() - len, s.size());
}

inline double rmsLinear (const Signal& s, size_t from = 0, size_t to = (size_t) -1)
{
    to = std::min (to, s.size());
    if (to <= from)
        return 0.0;
    double acc = 0.0;
    for (size_t i = from; i < to; ++i)
        acc += (double) s[i] * (double) s[i];
    return std::sqrt (acc / (double) (to - from));
}

inline double rmsDb (const Signal& s, size_t from = 0, size_t to = (size_t) -1) { return toDb (rmsLinear (s, from, to)); }

inline bool allFinite (const Signal& s)
{
    for (float v : s)
        if (! std::isfinite (v))
            return false;
    return true;
}

/** True if every sample is finite and |x| < bound. */
inline bool isBounded (const Signal& s, float bound = 64.0f)
{
    for (float v : s)
        if (! std::isfinite (v) || std::abs (v) >= bound)
            return false;
    return true;
}

/** Index of the largest |sample|. */
inline size_t peakPosition (const Signal& s)
{
    size_t best = 0;
    for (size_t i = 1; i < s.size(); ++i)
        if (std::abs (s[i]) > std::abs (s[best]))
            best = i;
    return best;
}

// ---------------------------------------------------------------- tolerances
// Results that "should not change" are compared with a margin, never bit for bit: compilers may
// fuse a multiply and an add (FMA, the default on ARM, e.g. Apple Silicon), which changes the last
// bit of a result. The errors seen are about 3e-8 (null tests near -145 dB); the margins below are
// far above that and still far below anything audible.

/** Largest per-sample difference accepted where the output must equal a reference (-100 dBFS). */
inline constexpr double kSampleTolerance = 1.0e-5;
/** Null test threshold (dB) where two signals must be the same. */
inline constexpr double kNullDb = -120.0;
/** Largest difference accepted between two parameter values (plain or normalised). */
inline constexpr double kParamTolerance = 1.0e-4;

/** Largest |a[i] - b[i]| over the common length; infinity when the lengths differ. */
inline double maxAbsDiff (const Signal& a, const Signal& b)
{
    if (a.size() != b.size())
        return std::numeric_limits<double>::infinity();
    double worst = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
        worst = std::max (worst, (double) std::abs ((double) a[i] - (double) b[i]));
    return worst;
}

/** True when a and b have the same length and every sample is within `tol`. */
inline bool nearlyEqual (const Signal& a, const Signal& b, double tol = kSampleTolerance)
{
    return maxAbsDiff (a, b) <= tol;
}

/** True when two sample values are within `tol`. */
inline bool sampleNear (double a, double b, double tol = kSampleTolerance) { return std::abs (a - b) <= tol; }

/** True when two parameter values are within `tol`. */
inline bool paramNear (double a, double b, double tol = kParamTolerance) { return std::abs (a - b) <= tol; }

/** RMS of (a - b), relative to the RMS of b, in dB (null test). */
inline double nullDb (const Signal& a, const Signal& b)
{
    Signal d (std::min (a.size(), b.size()));
    for (size_t i = 0; i < d.size(); ++i)
        d[i] = a[i] - b[i];
    return toDb (rmsLinear (d) / std::max (1.0e-20, rmsLinear (b)));
}

/** Gain in dB of a sample-by-sample mono processor `f(float)->float` at a frequency (steady state). */
inline double measureGainDb (const std::function<float (float)>& f, double freq, double fs = sampleRate())
{
    const int n = (int) (fs * 0.5);
    double inPeak = 0.0, outPeak = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) std::sin (2.0 * kTestPi * freq * i / fs);
        const float y = f (x);
        if (i > n / 2)
        {
            inPeak = std::max (inPeak, (double) std::abs (x));
            outPeak = std::max (outPeak, (double) std::abs (y));
        }
    }
    return toDb (outPeak / inPeak);
}

// ---------------------------------------------------------------- block processing
/** Runs `fn (float* data, int numSamples)` over `in` using a cycle of block sizes (default: a mix of
    sizes including 1, primes and larger blocks, to expose block-size dependent bugs). */
inline Signal processBlocks (const Signal& in, const std::function<void (float*, int)>& fn,
                             const std::vector<int>& blockSizes = { 64, 1, 127, 480, 333, 17, 1024 })
{
    Signal out = in;
    size_t pos = 0, k = 0;
    while (pos < out.size())
    {
        const int n = (int) std::min<size_t> ((size_t) blockSizes[k++ % blockSizes.size()], out.size() - pos);
        fn (out.data() + pos, n);
        pos += (size_t) n;
    }
    return out;
}

/** Robustness fuzz for a mono block processor: silence, denormals, noise, DC, impulses, sines, clipped
    noise, with random block sizes. Checks that the output is always finite and below `bound`. */
inline bool fuzzProcessor (const std::function<void (float*, int)>& fn, int numBlocks = 2000, float bound = 64.0f,
                           unsigned seed = 12345)
{
    std::mt19937 rng (seed);
    std::uniform_int_distribution<int> sizeDist (1, 4096);
    for (int b = 0; b < numBlocks; ++b)
    {
        const int n = sizeDist (rng);
        Signal in;
        switch (b % 8)
        {
            case 0: in = silence (n); break;
            case 1: in = denormal (n); break;
            case 2: in = noise (n, 1.0f, (unsigned) b); break;
            case 3: in = constant (n, b & 8 ? 1.0f : -1.0f); break;
            case 4: in = impulse (n, 0, 1.0f); break;
            case 5: in = sine (n, 50.0 + (double) (b % 97) * 150.0, -3.0); break;
            case 6: in = noise (n, 0.05f, (unsigned) b); break;
            default: in = noise (n, 8.0f, (unsigned) b); break; // way above full scale
        }
        fn (in.data(), n);
        if (! isBounded (in, bound))
            return false;
    }
    return true;
}
} // namespace ofxtest

#define OFX_CHECK(cond) ::ofxtest::report ((cond), #cond, __FILE__, __LINE__)

#define OFX_CHECK_NEAR(a, b, tol)                                                                       \
    do                                                                                                  \
    {                                                                                                   \
        const double ofxA = (a), ofxB = (b), ofxT = (tol);                                              \
        ::ofxtest::report (std::abs (ofxA - ofxB) <= ofxT, #a " ~= " #b, __FILE__, __LINE__,            \
                           "(got " + std::to_string (ofxA) + ", expected " + std::to_string (ofxB)      \
                               + " +/- " + std::to_string (ofxT) + ")");                                \
    } while (false)

#define OFX_TEST(name)                                                                                  \
    static void name();                                                                                 \
    static ::ofxtest::Registrar registrar_##name (#name, name);                                         \
    static void name()
