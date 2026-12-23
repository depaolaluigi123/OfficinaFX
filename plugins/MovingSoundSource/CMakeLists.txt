ofx_add_plugin(
  NAME MovingSoundSource
  PRODUCT_NAME "Officina Moving Sound Source"
  PLUGIN_CODE Odop
  DESCRIPTION "Moving-source simulation: distance gain, pan, motion pitch shift, air damping and room"
  VST3_CATEGORIES Fx Spatial)

# Renders the editor to a PNG without opening a window (run manually, not a CTest test):
#   movingsoundsource_gui_snapshot <output.png> [en|it]
if(OFX_BUILD_TESTS)
  add_executable(movingsoundsource_gui_snapshot tools/gui_snapshot.cpp)
  target_link_libraries(movingsoundsource_gui_snapshot PRIVATE MovingSoundSource_core juce::juce_recommended_config_flags)
  set_target_properties(movingsoundsource_gui_snapshot PROPERTIES FOLDER "OfficinaFX/MovingSoundSource")
endif()
