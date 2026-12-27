#include "OctaverPresets.h"

#include "OctaverIds.h"

namespace ofx::octaver
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Chord Organ",
          { { i::engine, (float) kPolyEngine }, { i::level[kSub2], 0.0f }, { i::level[kSub1], 90.0f }, { i::level[kDry], 80.0f },
            { i::level[kUp1], 70.0f }, { i::level[kUp2], 35.0f }, { i::upTone, 5000.0f } } },
        { "Deep Synth Bass",
          { { i::level[kSub2], 100.0f }, { i::level[kSub1], 100.0f }, { i::level[kDry], 40.0f }, { i::subDrive, 45.0f },
            { i::subTone, 700.0f }, { i::lowCut, 180.0f }, { i::output, -3.0f } } },
        { "Octave Shine",
          { { i::engine, (float) kPolyEngine }, { i::on[kSub2], 0.0f }, { i::on[kSub1], 0.0f }, { i::level[kUp1], 55.0f },
            { i::pan[kUp1], 40.0f }, { i::pan[kDry], -20.0f }, { i::upTone, 7000.0f } } },
    };
}
} // namespace ofx::octaver
