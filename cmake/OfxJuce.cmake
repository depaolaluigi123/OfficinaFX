# Compiles the JUCE modules used by the suite ONCE, into the static library ofx_juce.
#
# JUCE modules are INTERFACE libraries whose .cpp files are compiled again inside every target
# that links them. Here the module sources are moved into ofx_juce and removed from the module
# targets, which then act as pure usage requirements (include paths, definitions, system libs).
# Every other target (ofx_dsp, ofx_core, ofx_gui, plugins, tests) just links ofx_juce.
#
# juce_audio_plugin_client (and the format wrappers) are NOT touched: they stay in the plugin
# target, because they depend on the JucePlugin_* definitions that differ per plugin.

# Exact float comparisons are deliberate in this code (coefficient caches that recompute only when a value
# changed, exact zero, NaN probes), so that one warning is off; the rest of JUCE's recommended set stays.
# Appended to the same INTERFACE target so it comes after -Wfloat-equal on the command line.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
  target_compile_options(juce_recommended_warning_flags INTERFACE -Wno-float-equal)
endif()

set(_ofx_modules
  juce_core juce_events juce_data_structures juce_graphics juce_gui_basics juce_gui_extra
  juce_audio_basics juce_audio_devices juce_audio_formats juce_audio_processors juce_audio_utils
  juce_dsp)

set(_ofx_module_sources)
foreach(_m IN LISTS _ofx_modules)
  get_target_property(_srcs ${_m} INTERFACE_SOURCES)
  if(_srcs)
    foreach(_f IN LISTS _srcs)
      if(_f MATCHES "\\.(cpp|mm|c|m)$")
        list(APPEND _ofx_module_sources "${_f}")
      endif()
    endforeach()
  endif()
  set_property(TARGET ${_m} PROPERTY INTERFACE_SOURCES "")
endforeach()

add_library(ofx_juce STATIC ${_ofx_module_sources})
add_library(ofx::juce ALIAS ofx_juce)

target_link_libraries(ofx_juce
  PUBLIC
    juce::juce_audio_utils
    juce::juce_dsp
  PRIVATE
    juce::juce_recommended_config_flags)

target_compile_definitions(ofx_juce PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

# The module sources are third-party code compiled with the project flags but without warnings.
set_target_properties(ofx_juce PROPERTIES FOLDER "OfficinaFX/libs")
