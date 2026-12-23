#include "MovingSoundSourcePresets.h"

#include "MovingSoundSourceIds.h"

namespace ofx::movingsoundsource
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Drive-By", { { i::startX, -1.0f }, { i::startY, 0.4f }, { i::endX, 1.0f }, { i::endY, 0.4f },
                        { i::trackTime, 2.5f }, { i::scale, 40.0f }, { i::reverbAmt, 20.0f } } },
        { "Fly-Over", { { i::startX, -1.0f }, { i::startY, 0.8f }, { i::endX, 1.0f }, { i::endY, 0.8f },
                        { i::bend, 0.3f }, { i::trackTime, 6.0f }, { i::scale, 120.0f }, { i::airDampAmt, 80.0f },
                        { i::reverbAmt, 15.0f } } },
        { "Close Whoosh", { { i::startX, -0.8f }, { i::startY, 0.1f }, { i::endX, 0.8f }, { i::endY, 0.1f },
                            { i::trackTime, 0.8f }, { i::scale, 10.0f }, { i::reverbAmt, 10.0f },
                            { i::airDampAmt, 20.0f } } },
        { "Slow Orbit", { { i::startX, -0.6f }, { i::startY, 0.6f }, { i::endX, 0.6f }, { i::endY, 0.6f },
                          { i::bend, 1.0f }, { i::trackTime, 10.0f }, { i::scale, 15.0f }, { i::pitchAmt, 40.0f },
                          { i::reverbAmt, 35.0f }, { i::reverbTime, 1.6f } } },
        { "Ping-Pong Pass", { { i::direction, (float) kPingPong }, { i::startX, -1.0f }, { i::endX, 1.0f },
                              { i::trackTime, 1.5f }, { i::scale, 25.0f }, { i::reverbAmt, 25.0f } } },
        { "Reverse Approach", { { i::direction, (float) kReverse }, { i::centerTime, 80.0f }, { i::trackTime, 3.0f },
                                { i::scale, 60.0f }, { i::reverbAmt, 30.0f }, { i::reverbBright, 30.0f } } },
        { "Distant Room", { { i::startY, 1.0f }, { i::endY, 1.0f }, { i::trackTime, 8.0f }, { i::scale, 200.0f },
                            { i::airDampAmt, 100.0f }, { i::reverbAmt, 60.0f }, { i::reverbTime, 2.5f },
                            { i::pitchAmt, 60.0f } } },
    };
}
} // namespace ofx::movingsoundsource
