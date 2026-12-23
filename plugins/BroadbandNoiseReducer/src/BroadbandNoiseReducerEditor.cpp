#include "BroadbandNoiseReducerEditor.h"

#include "BroadbandNoiseReducerIds.h"

namespace ofx::broadbandnoisereducer
{
using namespace gui::theme;

BroadbandNoiseReducerEditor::BroadbandNoiseReducerEditor (BroadbandNoiseReducerProcessor& p)
    : OfxEditorBase (p, 840, 780),
      proc (p),
      header (p.getState(), p.getPresets(), "Broadband Noise Reducer", copper),
      graph (p),
      pMain ("panel.main", copper), pTime ("panel.time", copper), pLearn ("panel.learn", sage),
      pHiss ("panel.hiss", sage), pBands ("panel.bands", copper), pDial ("panel.dialogue", sage),
      pMeters ("panel.meters", sage),
      kAmount (p.getState(), ids::amount, "k.amount", copper),
      kThr (p.getState(), ids::threshold, "k.threshold", copper),
      kRed (p.getState(), ids::reduction, "k.reduction", copper),
      kAtt (p.getState(), ids::attack, "k.attack", copper),
      kRel (p.getState(), ids::release, "k.release", copper),
      kSmooth (p.getState(), ids::smoothing, "k.smoothing", copper),
      kTrans (p.getState(), ids::transients, "k.transients", copper),
      kHfF (p.getState(), ids::hfShelfFreq, "k.hfFreq", sage),
      kHfG (p.getState(), ids::hfShelfGain, "k.hfGain", sage),
      kHissR (p.getState(), ids::hissReduction, "k.hissRed", sage),
      kHissC (p.getState(), ids::hissCutoff, "k.hissCut", sage),
      kWarm (p.getState(), ids::warmth, "k.warmth", sage),
      kQ (p.getState(), ids::bandQ, "k.bandQ", sage),
      tLearn (p.getState(), ids::learn, "t.learn", sage),
      tAdaptive (p.getState(), ids::adaptive, "t.adaptive", sage),
      tListen (p.getState(), ids::listen, "t.listen", sage),
      tDeHiss (p.getState(), ids::deHiss, "t.deHiss", sage),
      tMs (p.getState(), ids::midSide, "t.midSide", sage),
      tSuggest (p.getState(), ids::suggest, "t.suggest", sage),
      cMode (p.getState(), ids::mode, "c.mode"),
      cRes (p.getState(), ids::resolution, "c.resolution"),
      mRed (gui::OfxMeter::Kind::Reduction, 1, "m.red"),
      mOut (gui::OfxMeter::Kind::Level, 2, "m.out")
{
    for (int k = 0; k < 5; ++k)
    {
        const auto n = juce::String (k + 1);
        kBand[k * 3] = std::make_unique<gui::OfxKnob> (p.getState(), ids::bandFreq[k], "k.bf" + n, copper);
        kBand[k * 3 + 1] = std::make_unique<gui::OfxKnob> (p.getState(), ids::bandThreshold[k], "k.bt" + n, copper);
        kBand[k * 3 + 2] = std::make_unique<gui::OfxKnob> (p.getState(), ids::bandReduction[k], "k.br" + n, copper);
    }
    for (int k = 0; k < 6; ++k)
        kDial[k] = std::make_unique<gui::OfxKnob> (p.getState(), ids::dband[k], "k.d" + juce::String (k + 1), sage);

    content.addAndMakeVisible (header);
    header.setBounds (0, 0, 840, 40);
    auto place = [this] (juce::Component& c, int x, int y, int w, int h) {
        content.addAndMakeVisible (c);
        c.setBounds (x, y + 212, w, h); // the graph takes the top 208 px
    };
    content.addAndMakeVisible (graph);
    graph.setBounds (8, 46, 824, 208);
    place (pMain, 8, 48, 372, 136);
    place (cMode, 16, 76, 92, 36);
    place (cRes, 16, 124, 92, 36);
    place (kAmount, 116, 76, 76, 100);
    place (kThr, 194, 76, 76, 100);
    place (kRed, 272, 76, 76, 100);

    place (pTime, 388, 48, 360, 136);
    place (kAtt, 394, 76, 84, 100);
    place (kRel, 480, 76, 84, 100);
    place (kSmooth, 566, 76, 84, 100);
    place (kTrans, 652, 76, 84, 100);

    place (pLearn, 8, 192, 372, 128);
    place (tLearn, 16, 220, 100, 24);
    place (tAdaptive, 16, 250, 100, 24);
    place (tListen, 16, 280, 100, 24);
    place (kHfF, 150, 218, 84, 98);
    place (kHfG, 240, 218, 84, 98);

    place (pHiss, 388, 192, 360, 128);
    place (tDeHiss, 396, 220, 100, 24);
    place (tMs, 396, 250, 100, 24);
    place (kHissR, 500, 218, 76, 98);
    place (kHissC, 580, 218, 76, 98);
    place (kWarm, 660, 218, 76, 98);

    place (pBands, 8, 328, 740, 108);
    for (int k = 0; k < 5; ++k)
        for (int j = 0; j < 3; ++j)
            place (*kBand[k * 3 + j], 14 + k * 146 + j * 48, 354, 48, 76);

    place (pDial, 8, 444, 740, 108);
    for (int k = 0; k < 6; ++k)
        place (*kDial[k], 16 + k * 84, 470, 80, 78);
    place (tSuggest, 530, 486, 100, 24);
    place (kQ, 640, 466, 80, 82);

    place (pMeters, 756, 48, 76, 272);
    place (mRed, 762, 74, 30, 240);
    place (mOut, 796, 74, 30, 240);

    finishSetup();
    startTimerHz (30);
}

BroadbandNoiseReducerEditor::~BroadbandNoiseReducerEditor()
{
    stopTimer();
}

void BroadbandNoiseReducerEditor::setParam (const char* id, float real)
{
    if (auto* prm = proc.getState().getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

void BroadbandNoiseReducerEditor::timerCallback()
{
    auto& m = proc.getMeters();
    mOut.setValue (0, juce::jmax (-100.0f, m.take (kMeterOutL)));
    mOut.setValue (1, juce::jmax (-100.0f, m.take (kMeterOutR)));
    mRed.setValue (0, juce::jmax (0.0f, m.get (kMeterReduction)));
    if (proc.takeLearnDone())
        setParam (ids::learn, 0.0f);
    graph.refresh();
    float s[6];
    if (proc.takeSuggestion (s))
    {
        for (int k = 0; k < 6; ++k)
            setParam (ids::dband[k], s[k]);
        setParam (ids::suggest, 0.0f);
    }
}
} // namespace ofx::broadbandnoisereducer
