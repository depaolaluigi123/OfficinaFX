ofx_add_plugin(
  NAME EnvelopeFX
  PRODUCT_NAME "Officina EnvelopeFX"
  PLUGIN_CODE Oenv
  DESCRIPTION "Transient-triggered envelope effects: volume, low-cut, high-cut, stutter and delay swept together"
  VST3_CATEGORIES Fx Modulation)

# Renders the editor to a PNG without opening a window (run manually, not a CTest test):
#   envelopefx_gui_snapshot <output.png> [en|it]
if(OFX_BUILD_TESTS)
  add_executable(envelopefx_gui_snapshot tools/gui_snapshot.cpp)
  target_link_libraries(envelopefx_gui_snapshot PRIVATE EnvelopeFX_core juce::juce_recommended_config_flags)
  set_target_properties(envelopefx_gui_snapshot PROPERTIES FOLDER "OfficinaFX/EnvelopeFX")
endif()
