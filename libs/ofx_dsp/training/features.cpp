// OfficinaFX - GPLv3.
// reads float32 raw mono audio at 12000 Hz, writes for every frame: ref(float32) + 63 * kFeatures uint8 features
#include <PolyPitchCore.h>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace ofx::dsp::polyimpl;
int main (int argc, char** argv)
{
    // usage: feat listfile   (lines: in out step)
    FILE* list = std::fopen (argv[1], "r");
    char in[1024], out[1024]; int step;
    Analyzer a; a.prepare (12000.0);
    while (std::fscanf (list, "%1023s %1023s %d", in, out, &step) == 3)
    {
        FILE* fi = std::fopen (in, "rb"); FILE* fo = std::fopen (out, "wb");
        a.reset();
        std::vector<float> x (4096); std::vector<float> f (kFeatures); std::vector<unsigned char> q ((size_t) kPitches * kFeatures);
        size_t n;
        while ((n = std::fread (x.data(), 4, x.size(), fi)) > 0)
            for (size_t i = 0; i < n; ++i)
                if (a.decimate (x[i]) && a.push (a.last()) && (a.frameCount() % step) == 0)
                {
                    for (int p = 0; p < kPitches; ++p)
                    {
                        a.features (p, f.data());
                        for (int k = 0; k < kFeatures; ++k) q[(size_t) (p * kFeatures + k)] = (unsigned char) (f[(size_t) k] * 255.0f + 0.5f);
                    }
                    std::fwrite (q.data(), 1, q.size(), fo);
                }
        std::fclose (fi); std::fclose (fo);
    }
}
