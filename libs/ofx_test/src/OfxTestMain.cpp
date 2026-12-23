// OfficinaFX - main() shared by every test executable (compiled into each of them by the
// `ofx_test` CMake target). Usage of the executable: <tests> [sampleRate]
#include <ofx/test/OfxTest.h>

#include <juce_events/juce_events.h>

#include <cstdlib>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc > 1)
        ofxtest::sampleRateRef() = std::atof (argv[1]);
    std::printf ("Sample rate: %.0f Hz\n", ofxtest::sampleRate());
    return ofxtest::runAll();
}
