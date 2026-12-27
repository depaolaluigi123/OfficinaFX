// OfficinaFX - GPLv3.
// runs the tracker on a float32 raw file: track file rate [lookAhead sensitivity maxNotes instrument gain]
#include <ofx/dsp/PolyPitchDetector.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using ofx::dsp::PolyPitchDetector;
int main (int argc, char** argv)
{
#ifdef _WIN32
    _setmode (_fileno (stderr), _O_BINARY);
#endif
    const double fs = std::atof (argv[2]);
    PolyPitchDetector::Config c;
    if (argc > 3) c.lookAheadSeconds = std::atof (argv[3]);
    if (argc > 4) c.sensitivity = std::atof (argv[4]);
    if (argc > 5) c.maxNotes = std::atoi (argv[5]);
    if (argc > 6 && std::atoi (argv[6])) c.instrument = PolyPitchDetector::Instrument::Bass;
    const float gain = argc > 7 ? (float) std::atof (argv[7]) : 1.0f;
    PolyPitchDetector d; d.prepare (fs, c);
    FILE* f = std::fopen (argv[1], "rb");
    std::vector<float> x; float buf[4096]; size_t n;
    while ((n = std::fread (buf, 4, 4096, f)) > 0) x.insert (x.end(), buf, buf + n);
    for (auto& v : x) v *= gain;
    std::fclose (f);
    const auto t0 = std::chrono::steady_clock::now();
    std::int64_t done = 0;
    for (size_t i = 0; i < x.size(); i += 128)
    {
        const int m = (int) std::min<size_t> (128, x.size() - i);
        d.push (x.data() + i, m);
        done += m;
        PolyPitchDetector::NoteEvent e;
        while (d.popEvent (e))
            std::printf ("%d %d %.4f %.3f %.1f %.4f\n", e.on ? 1 : 0, e.note, e.sample / fs, e.velocity, e.cents, done / fs);
    }
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    #ifndef OFX_POLY_DUMP
    std::fprintf (stderr, "cpu %.2f %%\n", 100.0 * s / (x.size() / fs));
#endif
}
