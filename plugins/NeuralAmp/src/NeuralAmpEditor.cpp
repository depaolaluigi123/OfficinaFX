#include "NeuralAmpEditor.h"

#include "NeuralAmpIds.h"

namespace ofx::neuralAmp
{
namespace
{
    const juce::Colour kAccent { 0xff4fb3bf }; // petrol blue

    gui::FilePicker::Problem problemFor (rig::SlotStatus status)
    {
        if (status == rig::SlotStatus::Missing)
            return gui::FilePicker::Problem::Missing;
        if (status == rig::SlotStatus::Invalid)
            return gui::FilePicker::Problem::Invalid;
        return gui::FilePicker::Problem::None;
    }
} // namespace

NeuralAmpEditor::NeuralAmpEditor (NeuralAmpProcessor& p)
    : OfxEditorBase (p, 900, 480),
      proc (p),
      header (p.getState(), p.getPresets(), "Neural Amp", kAccent),
      panelModel ("f.namModel", kAccent),
      panelCab ("f.cabIr", kAccent),
      panelGate ("p.gate", kAccent),
      panelAmp ("p.amp", kAccent),
      panelEq ("p.eq", kAccent),
      panelComp ("p.comp", kAccent),
      panelReverb ("p.reverb", kAccent),
      meterIn (gui::OfxMeter::Kind::Level, 2, "m.in"),
      meterOut (gui::OfxMeter::Kind::Level, 2, "m.out"),
      gateThresholdKnob (p.getState(), ids::gateThreshold, "k.threshold", kAccent),
      gainKnob (p.getState(), ids::gain, "k.gain", kAccent),
      levelKnob (p.getState(), ids::level, "k.level", kAccent),
      bassKnob (p.getState(), ids::bass, "k.bass", kAccent),
      midKnob (p.getState(), ids::mid, "k.mid", kAccent),
      trebleKnob (p.getState(), ids::treble, "k.treble", kAccent),
      compThresholdKnob (p.getState(), ids::compThreshold, "k.threshold", kAccent),
      compLevelKnob (p.getState(), ids::compLevel, "k.level", kAccent),
      reverbKnob (p.getState(), ids::reverb, "k.reverb", kAccent),
      gateToggle (p.getState(), ids::gateOn, "t.on", kAccent),
      eqToggle (p.getState(), ids::eqOn, "t.on", kAccent),
      compToggle (p.getState(), ids::compOn, "t.on", kAccent),
      reverbTypeChoice (p.getState(), ids::reverbType, "k.reverbType"),
      modelPicker (kAccent),
      cabPicker (kAccent)
{
    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        content.addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };
    place (header, 0, 0, 900, 40);
    place (meterIn, 6, 48, 30, 424);
    place (meterOut, 864, 48, 30, 424);

    // files
    place (panelModel, 42, 48, 405, 72);
    place (panelCab, 453, 48, 405, 72);
    place (modelPicker, 54, 80, 381, 30);
    place (cabPicker, 465, 80, 381, 30);

    // gate, amp, EQ
    place (panelGate, 42, 128, 190, 168);
    place (panelAmp, 238, 128, 232, 168);
    place (panelEq, 476, 128, 382, 168);
    place (gateToggle, 54, 200, 74, 24);
    place (gateThresholdKnob, 134, 164, 86, 120);
    place (gainKnob, 258, 164, 90, 120);
    place (levelKnob, 362, 164, 90, 120);
    place (eqToggle, 488, 200, 74, 24);
    place (bassKnob, 566, 164, 90, 120);
    place (midKnob, 660, 164, 90, 120);
    place (trebleKnob, 754, 164, 90, 120);

    // compressor, reverb
    place (panelComp, 42, 304, 405, 168);
    place (panelReverb, 453, 304, 405, 168);
    place (compToggle, 70, 376, 80, 24);
    place (compThresholdKnob, 186, 340, 96, 120);
    place (compLevelKnob, 306, 340, 96, 120);
    place (reverbKnob, 516, 340, 96, 120);
    place (reverbTypeChoice, 660, 366, 140, 46);

    modelPicker.setExtensions ({ "nam" });
    modelPicker.setClearable (true);
    modelPicker.onFileChosen = [this] (const juce::File& f) { proc.setNamFile (f); };
    modelPicker.onFileCleared = [this] { proc.setNamFile ({}); };
    cabPicker.setExtensions ({ "wav", "aif", "aiff", "flac", "ogg" });
    cabPicker.setClearable (true);
    cabPicker.onFileChosen = [this] (const juce::File& f) { proc.setIrFile (f); };
    cabPicker.onFileCleared = [this] { proc.setIrFile ({}); };
    refreshPickers();

    finishSetup();
    startTimerHz (30);
}

NeuralAmpEditor::~NeuralAmpEditor() { stopTimer(); }

void NeuralAmpEditor::refreshPickers()
{
    if (modelPicker.getFile() != proc.getNamFile())
        modelPicker.setFile (proc.getNamFile());
    modelPicker.setProblem (problemFor (proc.getNamStatus()));
    if (cabPicker.getFile() != proc.getIrFile())
        cabPicker.setFile (proc.getIrFile());
    cabPicker.setProblem (problemFor (proc.getIrStatus()));
}

void NeuralAmpEditor::timerCallback()
{
    auto& m = proc.getMeters();
    meterIn.setValue (0, juce::jmax (-100.0f, m.take (kMeterInL)));
    meterIn.setValue (1, juce::jmax (-100.0f, m.take (kMeterInR)));
    meterOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    meterOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    refreshPickers();
}
} // namespace ofx::neuralAmp
