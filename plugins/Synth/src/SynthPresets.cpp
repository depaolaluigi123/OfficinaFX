#include "SynthPresets.h"

#include "SynthParams.h"

namespace ofx::synth
{
namespace
{
    using Values = std::vector<std::pair<int, float>>;

    core::FactoryPreset preset (const char* name, const Values& values)
    {
        core::FactoryPreset p { name, {} };
        for (const auto& [index, value] : values)
            p.values.emplace_back (paramId (index), value);
        return p;
    }

    void append (Values& v, std::initializer_list<std::pair<int, float>> more) { v.insert (v.end(), more.begin(), more.end()); }

    void envelope (Values& v, int n, float attack, float decay, float sustain, float release)
    {
        append (v, { { env (n, eAttack), attack }, { env (n, eDecay), decay }, { env (n, eSustain), sustain }, { env (n, eRelease), release } });
    }

    void modulation (Values& v, int slot, int source, int dest, float amount, int via = sNone)
    {
        append (v, { { matrix (slot, mSource), (float) source }, { matrix (slot, mDest), (float) dest },
                     { matrix (slot, mAmount), amount }, { matrix (slot, mVia), (float) via } });
    }
}

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    std::vector<core::FactoryPreset> presets { { "Default", {} } };

    {
        Values v { { pVolume, -0.5f }, { pUnison, 3 }, { pDetune, 0.18f }, { pUniWidth, 0.9f }, { osc (1, oOn), 1 },
                   { osc (1, oFine), 7 }, { osc (1, oOctave), -1 }, { osc (1, oLevel), 0.6f }, { filter (0, fCutoff), 1700 },
                   { filter (0, fReso), 0.1f }, { filter (0, fKey), 0.3f }, { pChorusOn, 1 }, { pReverbOn, 1 },
                   { pReverbDecay, 3.5f }, { pReverbMix, 0.3f }, { lfo (0, lRate), 0.15f }, { lfo (0, lPerVoice), 0 } };
        envelope (v, 0, 700, 1500, 0.8f, 1800);
        modulation (v, 0, sLfo1, dCutoff1, 0.08f);
        modulation (v, 1, sWheel, dCutoff1, 0.3f);
        presets.push_back (preset ("Warm Pad", v));
    }
    {
        Values v { { pVolume, 5.5f }, { pMode, vmLegato }, { pGlide, 40 }, { pGlideMode, 1 }, { pSubOn, 1 },
                   { pSubWave, 2 }, { pSubLevel, 0.5f }, { osc (0, oLevel), 1.0f }, { filter (0, fType), ftLadder }, { filter (0, fCutoff), 350 },
                   { filter (0, fReso), 0.25f }, { filter (0, fDrive), 0.25f }, { filter (0, fEnv), 0.4f },
                   { filter (0, fKey), 0.4f }, { pVelAmount, 0.4f } };
        envelope (v, 0, 2, 400, 0.75f, 80);
        envelope (v, 1, 1, 220, 0.1f, 150);
        modulation (v, 0, sVelocity, dCutoff1, 0.1f);
        presets.push_back (preset ("Bass", v));
    }
    {
        Values v { { pVolume, 3.5f }, { pMode, vmLegato }, { pGlide, 60 }, { pGlideMode, 1 }, { osc (1, oOn), 1 },
                   { osc (1, oWave), wPulse }, { osc (1, oShape), 0.35f }, { osc (1, oFine), 8 }, { osc (1, oLevel), 0.6f },
                   { filter (0, fCutoff), 3200 }, { filter (0, fReso), 0.25f }, { filter (0, fKey), 0.5f }, { pDelayOn, 1 },
                   { pDelayMix, 0.22f }, { pReverbOn, 1 }, { pReverbMix, 0.12f }, { lfo (0, lRate), 5.5f }, { pBendRange, 2 } };
        envelope (v, 0, 5, 600, 0.8f, 180);
        modulation (v, 0, sLfo1, dPitch, 0.09f, sWheel);
        modulation (v, 1, sAftertouch, dCutoff1, 0.25f);
        presets.push_back (preset ("Lead", v));
    }
    {
        Values v { { pVolume, 4.0f }, { osc (0, oOn), 0 }, { pStringOn, 1 }, { pStringLevel, 1.0f }, { pStringDecay, 3.5f },
                   { pStringBright, 0.65f }, { filter (0, fOn), 0 }, { pReverbOn, 1 }, { pReverbMix, 0.22f }, { pWidthOn, 1 },
                   { pChorusOn, 1 }, { pChorusMix, 0.25f }, { pCompOn, 1 }, { pCompThreshold, -27 }, { pCompMakeup, 7 }, { pLimiterCeiling, -6 } };
        envelope (v, 0, 0.5f, 400, 1.0f, 600);
        presets.push_back (preset ("Pluck", v));
    }
    {
        Values v { { pVolume, 2.5f }, { osc (0, oWave), wBell }, { osc (0, oShape), 0.45f }, { osc (1, oOn), 1 },
                   { osc (1, oWave), wSine }, { osc (1, oOctave), 1 }, { osc (1, oFine), 4 }, { osc (1, oLevel), 0.3f },
                   { filter (0, fOn), 0 }, { pVoices, 12 }, { pReverbOn, 1 }, { pReverbMix, 0.35f }, { pReverbDecay, 4.0f } };
        envelope (v, 0, 1, 2800, 0.0f, 2200);
        presets.push_back (preset ("Bell", v));
    }
    {
        Values v { { pVolume, -9.5f }, { osc (0, oWave), wOrgan }, { osc (0, oShape), 0.55f }, { osc (1, oOn), 1 },
                   { osc (1, oWave), wSine }, { osc (1, oOctave), -1 }, { osc (1, oLevel), 0.45f }, { filter (0, fOn), 0 },
                   { pVelAmount, 0.0f }, { pVoices, 12 }, { pRotaryOn, 1 }, { pRotaryDrive, 0.2f }, { pReverbOn, 1 },
                   { pReverbMix, 0.15f } };
        envelope (v, 0, 5, 10, 1.0f, 40);
        presets.push_back (preset ("Organ", v));
    }
    {
        Values v { { pVolume, 0.0f }, { pUnison, 4 }, { pDetune, 0.22f }, { pUniWidth, 1.0f }, { osc (1, oOn), 1 },
                   { osc (1, oOctave), 1 }, { osc (1, oLevel), 0.35f }, { filter (0, fType), ftLp12 },
                   { filter (0, fCutoff), 4200 }, { filter (0, fKey), 0.3f }, { filter (1, fOn), 1 }, { filter (1, fCutoff), 180 },
                   { pChorusOn, 1 }, { pChorusMode, 1 }, { pReverbOn, 1 }, { pReverbMix, 0.28f }, { pReverbDecay, 2.8f } };
        envelope (v, 0, 280, 800, 0.85f, 700);
        presets.push_back (preset ("Strings", v));
    }
    {
        Values v { { pVolume, -1.0f }, { pUnison, 2 }, { pDetune, 0.12f }, { osc (1, oOn), 1 }, { osc (1, oFine), -6 },
                   { osc (1, oLevel), 0.7f }, { filter (0, fCutoff), 700 }, { filter (0, fReso), 0.1f },
                   { filter (0, fEnv), 0.42f }, { filter (0, fKey), 0.4f }, { filter (0, fDrive), 0.2f }, { pReverbOn, 1 },
                   { pReverbMix, 0.16f } };
        envelope (v, 0, 40, 500, 0.85f, 160);
        envelope (v, 1, 90, 500, 0.55f, 200);
        modulation (v, 0, sVelocity, dCutoff1, 0.12f);
        presets.push_back (preset ("Brass", v));
    }
    {
        // two sines, the second one only modulating: the modulation dies away like a struck tine
        Values v { { pVolume, 3.5f }, { osc (0, oWave), wSine }, { osc (1, oOn), 1 }, { osc (1, oWave), wSine },
                   { osc (1, oOctave), 1 }, { osc (1, oLevel), 0.0f }, { pFm21, 0.12f }, { filter (0, fOn), 0 },
                   { pVoices, 12 }, { pChorusOn, 1 }, { pChorusMix, 0.3f }, { pTremOn, 1 }, { pTremMode, 1 },
                   { pTremRate, 3.0f }, { pTremDepth, 0.12f }, { pReverbOn, 1 }, { pReverbMix, 0.18f } };
        envelope (v, 0, 2, 3000, 0.2f, 350);
        envelope (v, 1, 1, 900, 0.1f, 300);
        modulation (v, 0, sEnv2, dFm21, 0.2f);
        modulation (v, 1, sVelocity, dFm21, 0.1f);
        presets.push_back (preset ("Keys", v));
    }
    {
        Values v { { pVolume, 5.0f }, { osc (0, oWave), wPulse }, { osc (0, oShape), 0.3f }, { filter (0, fCutoff), 1200 },
                   { filter (0, fReso), 0.35f }, { filter (0, fEnv), 0.35f }, { pArpOn, 1 }, { pArpMode, arpUpDown },
                   { pArpOctaves, 2 }, { pArpGate, 0.55f }, { pArpStep + 3, stepRest }, { pArpStep + 10, stepTie },
                   { pArpVel + 0, 1.0f }, { pArpVel + 4, 1.0f }, { pArpVel + 8, 1.0f }, { pArpVel + 12, 1.0f },
                   { pDelayOn, 1 }, { pDelayMix, 0.25f }, { pReverbOn, 1 }, { pReverbMix, 0.15f },
                   { pCompOn, 1 }, { pCompThreshold, -35 }, { pCompRatio, 4 }, { pCompMakeup, 13.5f } };
        envelope (v, 0, 2, 250, 0.5f, 120);
        envelope (v, 1, 1, 180, 0.0f, 120);
        presets.push_back (preset ("Arp", v));
    }
    {
        Values v { { pVolume, 0.0f }, { osc (0, oWave), wTableSweep }, { osc (0, oShape), 0.3f }, { osc (1, oOn), 1 },
                   { osc (1, oWave), wTableDigital }, { osc (1, oOctave), -1 }, { osc (1, oLevel), 0.85f }, { osc (1, oPan), 0.4f },
                   { osc (0, oPan), -0.4f }, { osc (0, oLevel), 0.73f }, { pNoiseOn, 1 }, { pNoiseType, 2 }, { pNoiseColour, 0.62f }, { pNoiseLevel, 0.12f }, { pRouting, rParallel },
                   { filter (0, fType), ftBandPass }, { filter (0, fCutoff), 900 }, { filter (0, fReso), 0.3f },
                   { filter (1, fOn), 1 }, { filter (1, fType), ftLp12 }, { filter (1, fCutoff), 2500 },
                   { lfo (0, lWave), 6 }, { lfo (0, lRate), 0.7f }, { lfo (1, lWave), 1 }, { lfo (1, lRate), 0.11f },
                   { lfo (1, lPerVoice), 0 }, { pPhaserOn, 1 }, { pPhaserRate, 0.12f }, { pDelayOn, 1 }, { pDelayMix, 0.3f },
                   { pDelayFeedback, 0.55f }, { pReverbOn, 1 }, { pReverbMix, 0.4f }, { pReverbDecay, 6.0f } };
        envelope (v, 0, 1200, 3000, 0.7f, 3000);
        modulation (v, 0, sLfo1, dCutoff1, 0.2f);
        modulation (v, 1, sLfo2, dShape1, 0.5f);
        modulation (v, 2, sLfo2, dShape2, -0.4f);
        modulation (v, 3, sMacro1, dCutoff2, 0.4f);
        presets.push_back (preset ("Texture", v));
    }
    return presets;
}
} // namespace ofx::synth
