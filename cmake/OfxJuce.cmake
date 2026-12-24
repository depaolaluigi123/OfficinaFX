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

# ---------------------------------------------------------------- fixes in the LV2 plugin wrapper
# The plugins compile a copy of JUCE 7.0.12's LV2 wrapper, made here at configure time, with three
# fixes. The JUCE source tree is not modified, so this also works with OFX_JUCE_DIR. If a future JUCE
# version no longer contains one of the patched lines, configure stops: review the fixes then.
#  1. JUCE declares the ports of a bus that is disabled by default (the optional sidechain) as
#     lv2:connectionOptional, so a host may leave them unconnected (a null pointer), but then copies
#     every input port into the processing buffer without checking: the plugin crashes in such a host
#     (JUCE's own LV2 host does it). An unconnected input is now silence.
#  2. A value set by the host that the plugin rounds to its step (a stepped control) was never sent
#     back, so the host's slider could stay between two steps. The rounded value is now reported.
#  3. dsp.ttl declares pprop:rangeSteps for the continuous parameters that have a linear step, so
#     host sliders move by the plugin's steps (choices and switches already list their values).
# Each fix is a pair of variables, _ofx_lv2_old_<n> and _ofx_lv2_new_<n> (not a list: the code has ';').
set(_ofx_lv2_fixes 1 2 3)
set(_ofx_lv2_old_1 [=[
        for (auto i = 0, end = processor->getTotalNumInputChannels(); i < end; ++i)
            audio.copyFrom (i, 0, ports.getBufferForAudioInput (i), audio.getNumSamples());
]=])
set(_ofx_lv2_new_1 [=[
        for (auto i = 0, end = processor->getTotalNumInputChannels(); i < end; ++i)
        {
            if (const auto* input = ports.getBufferForAudioInput (i)) // OfficinaFX: optional ports may be null
                audio.copyFrom (i, 0, input, audio.getNumSamples());
            else
                audio.clear (i, 0, audio.getNumSamples());
        }
]=])
set(_ofx_lv2_old_2 [=[
                ScopedValueSetter<bool> scope (ignoreCallbacks, true);
                param->setValueNotifyingHost (scaledValue);
            }
]=])
set(_ofx_lv2_new_2 [=[
                {
                    ScopedValueSetter<bool> scope (ignoreCallbacks, true);
                    param->setValueNotifyingHost (scaledValue);
                }

                // OfficinaFX: a value that the plugin rounded to its step goes back to the host.
                if (! approximatelyEqual (scaledValue, param->getValue()))
                    stateCache.setValueAndBits (it->second, param->getValue(), newClientValue);
            }
]=])
set(_ofx_lv2_old_3 [=[
            if (param.isDiscrete() && 2 <= numSteps && numSteps < stepLimit)
]=])
set(_ofx_lv2_new_3 [=[
            // OfficinaFX: a continuous parameter with a linear step declares it, so that host sliders
            // move by the plugin's steps.
            if (const auto* stepped = dynamic_cast<const RangedAudioParameter*> (&param);
                stepped != nullptr && ! param.isDiscrete())
            {
                const auto& range = stepped->getNormalisableRange();

                if (range.interval > 0.0f && approximatelyEqual (range.skew, 1.0f))
                {
                    const auto steps = roundToInt ((range.end - range.start) / range.interval) + 1;

                    if (2 <= steps && steps <= 1000000)
                        os << " ;\n"
                              "\tpprop:rangeSteps " << steps;
                }
            }

            if (param.isDiscrete() && 2 <= numSteps && numSteps < stepLimit)
]=])

get_target_property(_ofx_lv2_sources juce_audio_plugin_client_LV2 INTERFACE_SOURCES)
set(_ofx_lv2_fixed_sources)
set(_ofx_lv2_fixed_dir "${CMAKE_BINARY_DIR}/juce_fixed/juce_audio_plugin_client")
foreach(_f IN LISTS _ofx_lv2_sources)
  if(_f MATCHES "juce_audio_plugin_client_LV2\\.(cpp|mm)$")
    get_filename_component(_ofx_lv2_dir "${_f}" DIRECTORY)
    file(READ "${_ofx_lv2_dir}/juce_audio_plugin_client_LV2.cpp" _ofx_lv2_code)
    string(REPLACE "\r\n" "\n" _ofx_lv2_code "${_ofx_lv2_code}") # the JUCE sources use CRLF
    foreach(_n IN LISTS _ofx_lv2_fixes)
      string(FIND "${_ofx_lv2_code}" "${_ofx_lv2_old_${_n}}" _ofx_lv2_at)
      if(_ofx_lv2_at EQUAL -1)
        message(FATAL_ERROR "cmake/OfxJuce.cmake: the LV2 wrapper of this JUCE version is not the expected one "
                            "(${_ofx_lv2_dir}/juce_audio_plugin_client_LV2.cpp): review LV2 fix ${_n}")
      endif()
      string(REPLACE "${_ofx_lv2_old_${_n}}" "${_ofx_lv2_new_${_n}}" _ofx_lv2_code "${_ofx_lv2_code}")
    endforeach()
    file(CONFIGURE OUTPUT "${_ofx_lv2_fixed_dir}/juce_audio_plugin_client_LV2.cpp" CONTENT "${_ofx_lv2_code}" @ONLY)
    if(_f MATCHES "\\.mm$")
      # macOS compiles the wrapper as Objective-C++, through a file that includes the .cpp.
      file(CONFIGURE OUTPUT "${_ofx_lv2_fixed_dir}/juce_audio_plugin_client_LV2.mm"
           CONTENT "#include \"juce_audio_plugin_client_LV2.cpp\"\n" @ONLY)
      list(APPEND _ofx_lv2_fixed_sources "${_ofx_lv2_fixed_dir}/juce_audio_plugin_client_LV2.mm")
    else()
      list(APPEND _ofx_lv2_fixed_sources "${_ofx_lv2_fixed_dir}/juce_audio_plugin_client_LV2.cpp")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_ofx_lv2_dir}/juce_audio_plugin_client_LV2.cpp")
  else()
    list(APPEND _ofx_lv2_fixed_sources "${_f}")
  endif()
endforeach()
if(NOT _ofx_lv2_fixed_sources MATCHES "juce_fixed")
  message(FATAL_ERROR "cmake/OfxJuce.cmake: the LV2 wrapper source of JUCE was not found")
endif()
set_property(TARGET juce_audio_plugin_client_LV2 PROPERTY INTERFACE_SOURCES "${_ofx_lv2_fixed_sources}")
