ofx_add_plugin(
  NAME Synth
  PRODUCT_NAME "Officina Synth"
  PLUGIN_CODE Osyn
  DESCRIPTION "Polyphonic synthesizer: generated sound only, two filters, modulation matrix, effects, arpeggiator"
  VST3_CATEGORIES Instrument Synth
  INSTRUMENT)

# Preset renderer (not a test): cmake --build <dir> --target Synth_render
if(OFX_BUILD_TESTS)
  add_executable(Synth_render EXCLUDE_FROM_ALL tools/render.cpp)
  target_link_libraries(Synth_render PRIVATE Synth_core juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
