# plugin_check: a small console program that loads one FINISHED .vst3 or .lv2 bundle as a host and
# runs a series of checks on it (see main.cpp). It is used by CTest (<Name>_vst3, <Name>_lv2) and
# scripts/test.sh.
#
# It has its OWN small static JUCE library with VST3 and LV2 hosting enabled. ofx_juce and the
# plugins are not touched: hosting is never enabled in the plugins.

set(_vc_modules juce_core juce_events juce_data_structures juce_graphics juce_gui_basics
    juce_audio_basics juce_audio_processors juce_gui_extra)

# Pick, from the module sources collected by cmake/OfxJuce.cmake, only the modules needed here.
set(_vc_sources)
foreach(_f IN LISTS _ofx_module_sources)
  foreach(_m IN LISTS _vc_modules)
    if(_f MATCHES "/${_m}/")
      list(APPEND _vc_sources "${_f}")
      break()
    endif()
  endforeach()
endforeach()
if(NOT _vc_sources)
  message(FATAL_ERROR "plugin_check: no JUCE module sources found (is cmake/OfxJuce.cmake included first?)")
endif()

add_library(plugin_check_juce STATIC ${_vc_sources})
target_link_libraries(plugin_check_juce
  PUBLIC
    juce::juce_audio_processors
    juce::juce_gui_extra
  PRIVATE
    juce::juce_recommended_config_flags)
target_compile_definitions(plugin_check_juce PUBLIC
  JUCE_PLUGINHOST_VST3=1
  JUCE_PLUGINHOST_LV2=1
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_MODAL_LOOPS_PERMITTED=1)
set_target_properties(plugin_check_juce PROPERTIES FOLDER "OfficinaFX/plugin_check")

add_executable(plugin_check main.cpp)
target_link_libraries(plugin_check PRIVATE plugin_check_juce juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})
set_target_properties(plugin_check PROPERTIES FOLDER "OfficinaFX/plugin_check")

