// OfficinaFX Synth - parameter indices and choice values. GPLv3.
#pragma once

namespace ofx::synth
{
inline constexpr int kOscCount = 3, kFilterCount = 2, kEnvCount = 3, kLfoCount = 4;
inline constexpr int kMatrixSlots = 12, kMacroCount = 4, kArpSteps = 16;
inline constexpr int kMaxVoices = 16, kMaxUnison = 7;

// ---------------------------------------------------------------- offsets inside each group
enum OscParam { oOn, oWave, oShape, oOctave, oSemi, oFine, oLevel, oPan, oPhase, oRetrig, oKeytrack, oRoute, kOscParams };
enum FilterParam { fOn, fType, fCutoff, fReso, fDrive, fKey, fEnv, kFilterParams };
enum EnvParam { eDelay, eAttack, eHold, eDecay, eSustain, eRelease, eCurve, kEnvParams };
enum LfoParam { lWave, lSync, lRate, lDiv, lMod, lFade, lOneShot, lPerVoice, kLfoParams };
enum MatrixParam { mSource, mDest, mAmount, mVia, kMatrixParams };

enum Fx { fxDrive, fxEq, fxChorus, fxPhaser, fxFlanger, fxTremolo, fxRotary, fxDelay, fxReverb, fxComp, fxWidth, kNumFx };

// ---------------------------------------------------------------- flat parameter index
enum Index : int
{
    pVolume, pVoices, pMode, pPriority, pGlide, pGlideMode, pUnison, pDetune, pUniWidth, pBendRange, pTune,
    pVelCurve, pVelAmount, pChannel, pInputLevel, pInputFilter, pRouting,
    pSync, pFm21, pFm31, pRing,
    pSubOn, pSubWave, pSubOctave, pSubLevel, pSubRoute,
    pNoiseOn, pNoiseType, pNoiseColour, pNoiseLevel, pNoiseRoute,
    pStringOn, pStringOctave, pStringDecay, pStringBright, pStringPos, pStringLevel, pStringRoute,
    pOsc,
    pFilter = pOsc + kOscCount * kOscParams,
    pEnv = pFilter + kFilterCount * kFilterParams,
    pLfo = pEnv + kEnvCount * kEnvParams,
    pMatrix = pLfo + kLfoCount * kLfoParams,
    pMacro = pMatrix + kMatrixSlots * kMatrixParams,
    pArpOn = pMacro + kMacroCount,
    pArpMode, pArpOctaves, pArpRate, pArpMod, pArpGate, pArpSwing, pArpLatch, pArpLength,
    pArpStep, // state of each step
    pArpVel = pArpStep + kArpSteps,
    // effects
    pDriveOn = pArpVel + kArpSteps, pDriveType, pDriveAmount, pDriveTone, pDriveMix,
    pEqOn, pEqLow, pEqMid, pEqFreq, pEqHigh,
    pChorusOn, pChorusMode, pChorusRate, pChorusDepth, pChorusMix,
    pPhaserOn, pPhaserRate, pPhaserDepth, pPhaserFeedback, pPhaserMix,
    pFlangerOn, pFlangerRate, pFlangerDepth, pFlangerFeedback, pFlangerMix,
    pTremOn, pTremMode, pTremSync, pTremRate, pTremDiv, pTremDepth,
    pRotaryOn, pRotarySpeed, pRotaryBalance, pRotaryDrive, pRotaryMix,
    pDelayOn, pDelaySync, pDelayTime, pDelayDiv, pDelayMod, pDelayFeedback, pDelayPingPong, pDelayDamp, pDelayMix,
    pReverbOn, pReverbSize, pReverbDecay, pReverbDamp, pReverbPre, pReverbMix,
    pCompOn, pCompThreshold, pCompRatio, pCompAttack, pCompRelease, pCompMakeup,
    pWidthOn, pWidthAmount,
    pLimiterOn, pLimiterCeiling,
    pFxOrder, // one slot per movable effect
    kNumParams = pFxOrder + kNumFx
};

constexpr int osc (int n, int field) noexcept { return pOsc + n * kOscParams + field; }
constexpr int filter (int n, int field) noexcept { return pFilter + n * kFilterParams + field; }
constexpr int env (int n, int field) noexcept { return pEnv + n * kEnvParams + field; }
constexpr int lfo (int n, int field) noexcept { return pLfo + n * kLfoParams + field; }
constexpr int matrix (int n, int field) noexcept { return pMatrix + n * kMatrixParams + field; }

// ---------------------------------------------------------------- choices
enum Wave { wSine, wTriangle, wSaw, wPulse, wOrgan, wBell, wVocal, wTableSweep, wTableDigital, wTableHollow, wSuperSaw, wNoise, kNumWaves };
enum FilterType { ftLp12, ftLp24, ftHp12, ftHp24, ftBandPass, ftNotch, ftComb, ftFormant, ftLadder, kNumFilterTypes };
enum Routing { rSerial, rParallel, rPerSource };
enum SourceRoute { toFilter1, toFilter2, toBoth, toOutput };
enum VoiceMode { vmPoly, vmMono, vmLegato };
enum Priority { prLast, prLow, prHigh };

enum ModSource
{
    sNone, sLfo1, sLfo2, sLfo3, sLfo4, sEnv1, sEnv2, sEnv3, sVelocity, sKey, sWheel, sAftertouch, sBend, sRandom,
    sMacro1, sMacro2, sMacro3, sMacro4, kNumSources
};

enum ModDest
{
    dNone, dPitch, dPitch1, dPitch2, dPitch3, dShape1, dShape2, dShape3, dLevel1, dLevel2, dLevel3,
    dPan1, dPan2, dPan3, dFm21, dFm31, dRing, dSubLevel, dNoiseLevel, dStringLevel,
    dCutoff1, dReso1, dDrive1, dCutoff2, dReso2, dDrive2, dAmp, dPan, dDetune,
    dLfoRate1, dLfoRate2, dLfoRate3, dLfoRate4,
    dDriveFx, dChorusDepth, dPhaserDepth, dDelayMix, dDelayFeedback, dReverbMix, dRotaryMix,
    kNumDests
};

enum ArpMode { arpUp, arpDown, arpUpDown, arpRandom, arpPlayed, arpChord };
enum ArpStepState { stepRest, stepNote, stepTie };
} // namespace ofx::synth
