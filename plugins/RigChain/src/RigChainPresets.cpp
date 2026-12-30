// OfficinaFX Rig Chain - factory presets. GPLv3.
#include "RigChainPresets.h"

#include "PedalDefs.h"
#include "RigChainIds.h"

namespace ofx::rigchain
{
namespace
{
using Values = std::vector<std::pair<juce::String, float>>;

/** A pedal with its default knobs, then the changes {knob index, position}. */
void add (Values& v, int position, int type, std::initializer_list<std::pair<int, float>> changes = {})
{
    const auto& info = pedalInfo (type);
    float k[kMaxKnobs];
    std::fill (std::begin (k), std::end (k), 0.5f);
    for (int i = 0; i < info.numKnobs; ++i)
        k[i] = info.knobs[i].def;
    for (const auto& c : changes)
        k[c.first] = c.second;
    v.emplace_back (ids::type (position), (float) type);
    for (int i = 0; i < kMaxKnobs; ++i)
        v.emplace_back (ids::knob (position, i), k[i]);
}
} // namespace

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    Values blues, ambient, funk;
    add (blues, 0, Compressor, { { 0, 0.35f } });
    add (blues, 1, Overdrive, { { 0, 0.45f }, { 1, 0.55f } });
    add (blues, kPlaces, Reverb, { { 3, 0.22f } });
    blues.emplace_back (ids::ampBass, 5.5f);
    blues.emplace_back (ids::ampEqOn, 1.0f);

    add (ambient, 0, Compressor, { { 0, 0.55f } });
    add (ambient, kPlaces, Chorus, { { 1, 0.4f }, { 3, 0.4f } });
    add (ambient, kPlaces + 1, Delay, { { 2, 0.45f }, { 4, 0.3f }, { 5, 0.2f } });
    add (ambient, kPlaces + 2, Reverb, { { 0, 6.0f / 14.0f }, { 1, 0.6f }, { 3, 0.4f } });

    add (funk, 0, Compressor, { { 0, 0.7f }, { 1, 0.35f } });
    add (funk, 1, Wah, { { 0, 0.5f }, { 1, 0.45f }, { 2, 0.55f }, { 3, 0.6f } });
    add (funk, 2, Phaser, { { 0, 0.4f }, { 4, 0.4f } });
    funk.emplace_back (ids::ampTreble, 6.0f);
    funk.emplace_back (ids::ampEqOn, 1.0f);

    return { { "Default", {} }, { "Blues Drive", blues }, { "Ambient Clean", ambient }, { "Funk", funk } };
}
} // namespace ofx::rigchain
