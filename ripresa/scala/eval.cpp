// temporary: runs the note tracker over WAV files; writes one (note, level) pair per 240 samples at 48 kHz
#include TRACKER
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
int main (int argc, char** argv)
{
    for (int a = 1; a + 1 < argc; a += 2)
    {
        FILE* f = std::fopen (argv[a], "rb");
        if (! f) { std::printf ("cannot open %s\n", argv[a]); return 1; }
        std::fseek (f, 0, SEEK_END); long size = std::ftell (f); std::fseek (f, 0, SEEK_SET);
        std::vector<unsigned char> d ((size_t) size);
        std::fread (d.data(), 1, d.size(), f); std::fclose (f);
        size_t p = 12; int ch = 1, bits = 16, fmt = 1; double fs = 48000; size_t at = 0, len = 0;
        while (p + 8 <= d.size())
        {
            uint32_t n; std::memcpy (&n, &d[p + 4], 4);
            if (! std::memcmp (&d[p], "fmt ", 4))
            {
                uint16_t v16; uint32_t v32;
                std::memcpy (&v16, &d[p + 8], 2); fmt = v16; std::memcpy (&v16, &d[p + 10], 2); ch = v16;
                std::memcpy (&v32, &d[p + 12], 4); fs = v32; std::memcpy (&v16, &d[p + 22], 2); bits = v16;
                if (fmt == 0xfffe) { std::memcpy (&v16, &d[p + 32], 2); fmt = v16; }
            }
            else if (! std::memcmp (&d[p], "data", 4)) { at = p + 8; len = std::min<size_t> (n, d.size() - at); break; }
            p += 8 + n + (n & 1);
        }
        ofx::pitchshifter::NoteTracker tracker;
        tracker.prepare (fs);
        FILE* o = std::fopen (argv[a + 1], "wb");
        const int bytes = bits / 8;
        const size_t frames = len / (size_t) (bytes * ch);
        const size_t hop = (size_t) (fs * 0.005);
        double energy = 0;
        for (size_t i = 0; i < frames; ++i)
        {
            double x = 0;
            for (int c = 0; c < ch; ++c)
            {
                const unsigned char* s = &d[at + (i * (size_t) ch + (size_t) c) * (size_t) bytes];
                if (fmt == 3) { float v; std::memcpy (&v, s, 4); x += v; }
                else if (bytes == 2) { int16_t v; std::memcpy (&v, s, 2); x += v / 32768.0; }
                else if (bytes == 3) { int32_t v = (int32_t) ((uint32_t) s[0] << 8 | (uint32_t) s[1] << 16 | (uint32_t) s[2] << 24); x += v / 2147483648.0; }
                else { int32_t v; std::memcpy (&v, s, 4); x += v / 2147483648.0; }
            }
            x /= ch;
            const int note = tracker.push (x);
            energy += x * x;
            if ((i + 1) % hop == 0)
            {
                const float out[2] = { (float) note, (float) std::sqrt (energy / (double) hop) };
                std::fwrite (out, sizeof (float), 2, o);
                energy = 0;
            }
        }
        std::fclose (o);
    }
    return 0;
}
