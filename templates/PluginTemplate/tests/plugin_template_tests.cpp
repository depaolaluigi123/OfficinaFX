// Tests of the template plugin. Every file in tests/ is built into <Name>_tests and run by CTest at 44.1 and 96 kHz.
// Generic checks (fuzz, state, mono, bypass, translations, editor, presets) come from ofx/test/ProcessorTests.h.
#include <ofx/test/ProcessorTests.h>

#include <PluginTemplateIds.h>
#include <PluginTemplateProcessor.h>

using namespace ofx::pluginTemplate;
using ofxtest::Rig;

namespace
{
using Plugin = PluginTemplateProcessor;
}

OFX_TEST (unity_gain_is_transparent)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -12.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.05);
}

OFX_TEST (gain_parameter_scales_the_signal)
{
    Rig<Plugin> rig;
    rig.set (ids::gain, 6.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2) - ofxtest::peakDbTail (in, 0.2), 6.0, 0.1);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }