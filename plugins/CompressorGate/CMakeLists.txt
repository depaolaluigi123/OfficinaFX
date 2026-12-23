ofx_add_plugin(
  NAME CompressorGate
  PRODUCT_NAME "Officina Compressor Gate"
  PLUGIN_CODE Ocmp
  DESCRIPTION "Compressor and gate/expander with sidechain filter"
  VST3_CATEGORIES Fx Dynamics)

# Renders the editor to a PNG without opening a window (run manually, not a CTest test):
#   compressorgate_gui_snapshot <output.png> [en|it]
if(OFX_BUILD_TESTS)
  add_executable(compressorgate_gui_snapshot tools/gui_snapshot.cpp)
  target_link_libraries(compressorgate_gui_snapshot PRIVATE CompressorGate_core juce::juce_recommended_config_flags)
  set_target_properties(compressorgate_gui_snapshot PROPERTIES FOLDER "OfficinaFX/CompressorGate")
endif()
