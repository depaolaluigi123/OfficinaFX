#include "TransientShaperPresets.h"

#include "TransientShaperIds.h"

namespace ofx::transientshaper
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Drum Snap", { { i::attack, 60.0f }, { i::attackDuration, 8.0f }, { i::attackShape, (float) kSharp },
                         { i::sustain, -20.0f }, { i::sustainDuration, 200.0f } } },
        { "Tight Kit", { { i::attack, 30.0f }, { i::sustain, -55.0f }, { i::sustainDuration, 250.0f },
                         { i::guard, (float) kGuardLimit } } },
        { "Room Bloom", { { i::attack, -20.0f }, { i::attackShape, (float) kSoft }, { i::sustain, 60.0f },
                          { i::sustainDuration, 600.0f }, { i::guard, (float) kGuardClip } } },
        { "Soften Picking", { { i::attack, -50.0f }, { i::attackDuration, 15.0f }, { i::attackShape, (float) kSoft },
                              { i::sustain, 10.0f } } },
        { "Bass Control", { { i::mode, (float) kMultiband }, { i::xover[0], 120.0f }, { i::xover[1], 800.0f },
                            { i::xover[2], 5000.0f }, { i::bandSustain[0], -40.0f }, { i::bandAttack[1], 30.0f },
                            { i::bandAttack[3], 20.0f } } },
        { "Cymbal Tamer", { { i::mode, (float) kMultiband }, { i::bandAttack[3], -45.0f }, { i::bandSustain[3], -30.0f },
                            { i::bandOn[0], 0.0f } } },
        { "Punch Mix Bus", { { i::attack, 25.0f }, { i::attackSens, 50.0f }, { i::sustain, 10.0f },
                             { i::mix, 80.0f }, { i::guard, (float) kGuardLimit } } },
    };
}
} // namespace ofx::transientshaper
