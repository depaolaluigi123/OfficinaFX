// OfficinaFX Rig Chain - pedal factory. GPLv3.
#include "DelayPedal.h"
#include "DistortionPedals.h"
#include "DrivePedals.h"
#include "DrivePedals2.h"
#include "DynPedals.h"
#include "DynPedals2.h"
#include "EqPedals.h"
#include "FilterPedals.h"
#include "FilterPedals2.h"
#include "ModPedals.h"
#include "ModPedals2.h"
#include "OverdrivePedals.h"
#include "PitchPedals.h"
#include "RigPedals.h"
#include "SynthPedal.h"
#include "TimePedals.h"
#include "TransistorFuzz.h"
#include "TrebleBooster.h"
#include "TubeDrive.h"

namespace ofx::rigchain
{
std::unique_ptr<Pedal> createPedal (int type)
{
    switch (type)
    {
        case Tuner: return std::make_unique<TunerPedal>();
        case NoiseGate: return std::make_unique<NoiseGatePedal>();
        case Compressor: return std::make_unique<CompressorPedal>();
        case Boost: return std::make_unique<BoostPedal>();
        case Overdrive: return std::make_unique<OverdrivePedal>();
        case Distortion: return std::make_unique<DistortionPedal>();
        case Fuzz: return std::make_unique<FuzzPedal>();
        case Wah: return std::make_unique<WahPedal>();
        case Octaver: return std::make_unique<OctaverPedal>();
        case Equalizer: return std::make_unique<EqualizerPedal>();
        case Chorus: return std::make_unique<ChorusPedal>();
        case Flanger: return std::make_unique<FlangerPedal>();
        case Phaser: return std::make_unique<PhaserPedal>();
        case Vibe: return std::make_unique<VibePedal>();
        case Vibrato: return std::make_unique<VibratoPedal>();
        case Tremolo: return std::make_unique<TremoloPedal>();
        case Delay: return std::make_unique<DelayPedal>();
        case Reverb: return std::make_unique<ReverbPedal>();
        case Limiter: return std::make_unique<LimiterPedal>();
        case MultiComp: return std::make_unique<MultiCompPedal>();
        case Swell: return std::make_unique<SwellPedal>();
        case Volume: return std::make_unique<VolumePedal>();
        case Transient: return std::make_unique<TransientPedal>();
        case NoiseReducer: return std::make_unique<NoiseReducerPedal>();
        case TrebleBooster: return std::make_unique<TrebleBoosterPedal>();
        case HighGain: return std::make_unique<HighGainPedal>();
        case BassDrive: return std::make_unique<BassDrivePedal>();
        case OctaveFuzz: return std::make_unique<OctaveFuzzPedal>();
        case Preamp: return std::make_unique<PreampPedal>();
        case BitCrusher: return std::make_unique<BitCrusherPedal>();
        case TapeSat: return std::make_unique<TapeSatPedal>();
        case Feedbacker: return std::make_unique<FeedbackerPedal>();
        case EnvFilter: return std::make_unique<EnvFilterPedal>();
        case Formant: return std::make_unique<FormantPedal>();
        case StepFilter: return std::make_unique<StepFilterPedal>();
        case GraphicEq: return std::make_unique<GraphicEqPedal>();
        case ParametricEq: return std::make_unique<ParametricEqPedal>();
        case AcousticSim: return std::make_unique<AcousticSimPedal>();
        case PitchShift: return std::make_unique<PitchShiftPedal>();
        case Harmonizer: return std::make_unique<HarmonizerPedal>();
        case Resonator: return std::make_unique<ResonatorPedal>();
        case GuitarSynth: return std::make_unique<GuitarSynthPedal>();
        case Rotary: return std::make_unique<RotaryPedal>();
        case RingMod: return std::make_unique<RingModPedal>();
        case Doubler: return std::make_unique<DoublerPedal>();
        case AutoPan: return std::make_unique<AutoPanPedal>();
        case Ensemble: return std::make_unique<EnsemblePedal>();
        case Slicer: return std::make_unique<SlicerPedal>();
        case Widener: return std::make_unique<WidenerPedal>();
        case ReverseDelay: return std::make_unique<ReverseDelayPedal>();
        case MultiDelay: return std::make_unique<MultiDelayPedal>();
        case GrainDelay: return std::make_unique<GrainDelayPedal>();
        case Shimmer: return std::make_unique<ShimmerPedal>();
        case ReverseVerb: return std::make_unique<ReverseVerbPedal>();
        case Stutter: return std::make_unique<StutterPedal>();
        case ClearDrive: return std::make_unique<ClearDrivePedal>();
        case RawDrive: return std::make_unique<RawDrivePedal>();
        case RawDist: return std::make_unique<RawDistPedal>();
        case SustainFuzz: return std::make_unique<SustainFuzzPedal>();
        case GuitarEq: return std::make_unique<SliderEqPedal> (false);
        case BassEq: return std::make_unique<SliderEqPedal> (true);
        case TransistorFuzz: return std::make_unique<TransistorFuzzPedal>();
        case TubeDrive: return std::make_unique<TubeDrivePedal>();
        default: return nullptr;
    }
}
} // namespace ofx::rigchain
