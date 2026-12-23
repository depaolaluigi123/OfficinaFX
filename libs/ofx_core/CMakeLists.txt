file(GLOB OFX_CORE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(ofx_core STATIC ${OFX_CORE_SOURCES})
add_library(ofx::core ALIAS ofx_core)

target_include_directories(ofx_core PUBLIC include)

target_link_libraries(ofx_core
  PUBLIC
    ofx_dsp
    ofx_juce
  PRIVATE
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
set_target_properties(ofx_core PROPERTIES FOLDER "OfficinaFX/libs")
