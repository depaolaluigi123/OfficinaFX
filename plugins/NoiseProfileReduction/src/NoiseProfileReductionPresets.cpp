#include "NoiseProfileReductionPresets.h"

#include "NoiseProfileReductionIds.h"

namespace ofx::noiseprofilereduction
{
namespace
{
    using Values = std::vector<std::pair<juce::String, float>>;

    /** Adds point k (0..23): the curve is added to the profile line, so a positive gain removes more noise there. */
    void addPoint (Values& v, int k, CurveType type, float freq, float gain, float q = 1.0f, int slope = 1)
    {
        v.push_back ({ ids::curve (k, ids::cpOn), 1.0f });
        v.push_back ({ ids::curve (k, ids::cpType), (float) type });
        v.push_back ({ ids::curve (k, ids::cpFreq), freq });
        v.push_back ({ ids::curve (k, ids::cpGain), gain });
        v.push_back ({ ids::curve (k, ids::cpQ), q });
        v.push_back ({ ids::curve (k, ids::cpSlope), (float) slope });
    }

    Values curveBase (float threshold, float reduction)
    {
        return { { ids::source, (float) kProfileA }, { ids::threshold, threshold }, { ids::reduction, reduction },
                 { ids::shapeMode, (float) kShapeCurve } };
    }
} // namespace

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;

    // Hiss only: the line is lifted over the highs, where the hiss is, and lowered over the body of the sound.
    auto hiss = curveBase (14.0f, 0.0f);
    addPoint (hiss, 0, kHighShelf, 4500.0f, 14.0f, 0.7071f);
    addPoint (hiss, 1, kLowShelf, 900.0f, -10.0f, 0.7071f);

    // Mains hum at 50 Hz and its harmonics, plus the hiss above.
    auto humAndHiss = curveBase (14.0f, 15.0f);
    addPoint (humAndHiss, 0, kBell, 50.0f, 18.0f, 12.0f);
    addPoint (humAndHiss, 1, kBell, 100.0f, 16.0f, 12.0f);
    addPoint (humAndHiss, 2, kBell, 150.0f, 14.0f, 12.0f);
    addPoint (humAndHiss, 3, kBell, 250.0f, 10.0f, 12.0f);
    addPoint (humAndHiss, 4, kHighShelf, 5000.0f, 12.0f, 0.7071f);

    // The voice is protected: less removal from the fundamentals to the sibilants, more outside.
    auto voice = curveBase (16.0f, 0.0f);
    addPoint (voice, 0, kLowCut, 70.0f, 0.0f, 0.7071f, 3);
    addPoint (voice, 1, kLowShelf, 140.0f, 10.0f, 0.7071f);
    addPoint (voice, 2, kBell, 1600.0f, -14.0f, 0.5f);
    addPoint (voice, 3, kBell, 3200.0f, -10.0f, 1.2f);
    addPoint (voice, 4, kHighShelf, 9000.0f, 8.0f, 0.7071f);

    const auto src = [] (Source s) { return std::pair<juce::String, float> { ids::source, (float) s }; };
    return {
        { "Default", {} },
        // for a profile learned from the recording
        { "Learned Gentle", { src (kProfileA), { i::threshold, 12.0f }, { i::reduction, 0.0f } } },
        { "Learned Medium", { src (kProfileA), { i::threshold, 18.0f }, { i::reduction, 0.0f } } },
        { "Learned Strong", { src (kProfileA), { i::threshold, 24.0f }, { i::reduction, 40.0f }, { i::release, 600.0f } } },
        { "Learned Speech", { src (kProfileA), { i::threshold, 16.0f }, { i::reduction, 0.0f }, { i::attack, 15.0f },
                              { i::release, 300.0f } } },
        // when the noise is never heard alone: set the threshold by ear
        { "White Noise", { src (kWhite), { i::threshold, -8.0f }, { i::reduction, 0.0f } } },
        { "Pink Noise", { src (kPink), { i::threshold, -8.0f }, { i::reduction, 0.0f } } },
        { "Tape Hiss", { src (kTapeHiss), { i::threshold, -8.0f }, { i::reduction, 0.0f } } },
        { "Record Surface", { src (kRecordSurface), { i::threshold, -8.0f }, { i::reduction, 0.0f } } },
        { "Air Conditioning", { src (kVentilation), { i::threshold, -8.0f }, { i::reduction, 10.0f }, { i::resolution, 2.0f } } },
        { "Low Rumble", { src (kRumble), { i::threshold, -8.0f }, { i::reduction, 15.0f }, { i::resolution, 2.0f } } },
        { "Computer Fan", { src (kFan), { i::threshold, -8.0f }, { i::reduction, 10.0f } } },
        // the curve of points shapes the line (learn the noise into profile A first)
        { "Curve Hiss Only", hiss },
        { "Curve Hum And Hiss", humAndHiss },
        { "Curve Protect Voice", voice },
        // gentle, for a voice: hiss above 4 kHz is lifted over, the rest is barely touched
        { "Soft Voice", { src (kWhite), { i::threshold, -7.0f }, { i::reduction, 0.0f }, { i::shelfFreq, 4000.0f },
                          { i::shelfGain, 9.2f }, { i::shelfWidth, 2.0f } } },
    };
}
} // namespace ofx::noiseprofilereduction
