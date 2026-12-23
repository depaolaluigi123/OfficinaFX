// Renders the Transient Envelope Effects editor to a PNG without opening a window.
// Usage: envelopefx_gui_snapshot <output.png> [en|it]
#include <EnvelopeFXEditor.h>
#include <EnvelopeFXIds.h>

#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File out = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                    : juce::File::getCurrentWorkingDirectory().getChildFile ("envfx_gui.png");
    const bool italian = argc > 2 && juce::String (argv[2]) == "it";

    ofx::envelopefx::EnvelopeFXProcessor proc;
    ofx::core::Translations::get().setLanguage (italian ? ofx::Language::Italian : ofx::Language::English, false);
    proc.setRateAndBufferSizeDetails (48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    proc.getPresets().loadPreset (6);
    auto set = [&proc] (const char* id, float v)
    {
        auto* p = proc.getState().getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    };

    set (ofx::envelopefx::ids::lowCutRange, 60.0f);
    set (ofx::envelopefx::ids::glitchRange, 40.0f);
    // run some audio so that the meters have something to show
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 45; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const int t = i + 512 * b;
            const float s = (t % 12000) < 2000 ? 0.35f * std::sin (0.05f * (float) t) : 0.0f;
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, 0.8f * s);
        }
        proc.processBlock (buffer, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    if (auto* ce = dynamic_cast<ofx::envelopefx::EnvelopeFXEditor*> (editor.get()))
        ce->refreshFromMeters();
    editor->setSize (800, 566);

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk())
    {
        std::printf ("cannot write %s\n", out.getFullPathName().toRawUTF8());
        return 1;
    }
    juce::PNGImageFormat png;
    png.writeImageToStream (image, stream);
    std::printf ("wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    return 0;
}
