// the one-note tracker on a float32 raw file at 12000 Hz: monotrack file wait bass
#include <MonoNoteTracker.h>
#include <cstdio>
#include <cstdlib>
int main (int argc, char** argv)
{
    const double fs = 12000.0;
    const bool bass = argc > 3 && std::atoi (argv[3]);
    ofx::a2m::MonoNoteTracker t;
    t.prepare (fs, bass);
    ofx::a2m::MonoNoteTracker::Settings s;
    s.wait = std::atof (argv[2]);
    if (bass) { s.low = 26; s.high = 67; }
    t.setSettings (s);
    FILE* f = std::fopen (argv[1], "rb");
    float x; long long i = 0;
    ofx::a2m::MonoNoteTracker::NoteEvent e;
    while (std::fread (&x, 4, 1, f) == 1)
    {
        t.push (x);
        ++i;
        while (t.popEvent (e))
            std::printf ("%d %d %.4f %.3f %.1f %.4f\n", e.on ? 1 : 0, e.note, e.sample / fs, e.velocity, e.cents, i / fs);
    }
}
