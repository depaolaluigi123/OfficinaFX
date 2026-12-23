// Officina Amp - tables of constants of the four channels (head voicing), the three pedals and the cabinets.
// Generic circuits of our own; every number here is a design choice of this plugin.
#pragma once

namespace ofx::amp
{
/** Component values (ohm, farad) of the passive tone network, see AmpDsp.h (ToneStack).
    rt treble pot, rb bass pot, rm mid pot, rs slope resistor, c1 treble capacitor, c2 bass capacitor, c3 mid capacitor. */
struct StackValues
{
    double rt, rb, rm, rs, c1, c2, c3;
};

/** One channel of the head. Drive values are in dB relative to the unity signal of the model (1.0 = the nominal
    swing of a stage). "Knob" values run 0..10. */
struct ChannelVoicing
{
    // input
    double couplingHz;         ///< input coupling high-pass
    double brightDb;           ///< bright switch: shelf above 1.8 kHz at gain 0, shrinks to 0 at gain 10
    // stage 1: drive dB = base + (gain - 5) * slope
    double s1BaseDb, s1SlopeDb;
    double s1Pos, s1Neg;       ///< output limits of the positive / negative half wave
    double biasDepth;          ///< grid conduction: bias shift per unit of overdrive (time constant 20 ms)
    double biasThreshold;
    // between the stages
    double interLpHz, interHpHz;
    // stage 2
    double s2DriveDb, s2Pos, s2Neg;
    // optional stage 3 (Lead)
    bool hasStage3;
    double s3HpHz, s3DriveDb, s3Pos, s3Neg, s3LpHz;
    // tone stack
    StackValues stack;
    double stackMakeupDb;
    // power stage
    double masterBaseDb, masterSlopeDb; ///< drive dB = base + (master - 5) * slope
    double crossover;                   ///< depth of the crossover softness (0..0.1)
    double sagHeadroom, sagGain;        ///< loss of headroom / gain at full sag and full supply load
    // after the power stage (base rate)
    double presenceHz, presenceGain;    ///< presence at 10: shelf gain (linear, added) above presenceHz
    double xfmrHpHz, xfmrLpHz, xfmrQ;
    double trimDb;                      ///< output trim (level matching between the channels)
};

inline constexpr ChannelVoicing kVoicing[4] = {
    // Clean
    { 25.0, 6.0,
      3.0, 3.0, 1.0, 1.15, 0.30, 0.8,
      7000.0, 40.0,
      1.0, 1.0, 1.1,
      false, 0.0, 0.0, 0.0, 0.0, 0.0,
      { 250e3, 1.0e6, 250e3, 100e3, 250e-12, 6.8e-9, 33e-9 }, 14.0,
      -8.0, 4.0, 0.03, 0.35, 0.35,
      2400.0, 0.50,
      70.0, 8800.0, 0.8,
      -1.8 },
    // Crunch
    { 45.0, 5.0,
      10.0, 4.5, 1.0, 1.2, 0.35, 0.6,
      6500.0, 70.0,
      10.0, 1.0, 1.15,
      false, 0.0, 0.0, 0.0, 0.0, 0.0,
      { 250e3, 1.0e6, 100e3, 56e3, 470e-12, 10e-9, 22e-9 }, 10.0,
      -7.0, 4.0, 0.03, 0.45, 0.45,
      2600.0, 0.55,
      80.0, 8200.0, 0.85,
      -11.3 },
    // Lead
    { 70.0, 3.0,
      19.0, 5.0, 1.0, 1.25, 0.40, 0.5,
      5500.0, 110.0,
      15.0, 1.0, 1.25,
      true, 220.0, 14.0, 1.0, 1.3, 5200.0,
      { 250e3, 500e3, 100e3, 56e3, 250e-12, 6.8e-9, 33e-9 }, 10.0,
      2.0, 4.0, 0.02, 0.45, 0.45,
      2800.0, 0.60,
      90.0, 7400.0, 0.9,
      -19.8 },
    // Bass
    { 22.0, 5.0,
      4.0, 3.0, 1.0, 1.1, 0.20, 0.9,
      6000.0, 28.0,
      3.0, 1.0, 1.1,
      false, 0.0, 0.0, 0.0, 0.0, 0.0,
      { 250e3, 1.0e6, 100e3, 56e3, 470e-12, 10e-9, 22e-9 }, 14.0,
      -10.0, 4.0, 0.03, 0.35, 0.35,
      1800.0, 0.35,
      32.0, 6800.0, 0.8,
      -4.0 },
};
} // namespace ofx::amp
