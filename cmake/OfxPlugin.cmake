# ofx_add_plugin(NAME <FolderName>
#                PRODUCT_NAME <string>
#                PLUGIN_CODE <4 chars, unique in the suite>
#                [DESCRIPTION <string>]
#                [VST3_CATEGORIES <cat> ...]        (default: Fx)
#                [SOURCES <files> ...]              (default: src/*.cpp except the entry point)
#                [ENTRY <file>]                     (default: src/PluginEntry.cpp)
#                [TESTS <files> ...]                (default: tests/*.cpp, if any)
#                [TEST_RATES <hz> ...]              (default: 44100 96000)
#                [MIDI_INPUT]                       (flag, default off: advertise MIDI input to the host)
#                [MIDI_OUTPUT]                      (flag, default off: the plugin sends MIDI to the host)
#                [INSTRUMENT]                       (flag, default off: listed as an instrument; implies MIDI_INPUT)
#                [LINK <targets> ...])              (extra libraries for the plugin and its tests)
#
# Creates, for a plugin that lives in plugins/<Name>:
#   <Name>_core   static library with the plugin code (processor, engine, editor...)
#   <Name>        the JUCE plugin targets (<Name>_VST3, <Name>_LV2), built from the entry point + <Name>_core
#   <Name>_tests  test executable (only if tests exist and OFX_BUILD_TESTS is ON), registered in
#                 CTest as <Name>_<rate> for every rate in TEST_RATES.
#   <Name>_vst3, <Name>_lv2  CTest checks of the finished VST3 and LV2 bundles (scripts/plugin_check).
#
# The LV2 URI is urn:officinafx:<name in lower case>. Hosts store it in their sessions: like the
# PLUGIN_CODE, it must never change once a plugin is published.
#
# Nothing outside the plugin folder needs to change when a plugin is added.
function(ofx_add_plugin)
  set(options MIDI_INPUT MIDI_OUTPUT INSTRUMENT)
  set(one_value NAME PRODUCT_NAME PLUGIN_CODE DESCRIPTION ENTRY)
  set(multi_value VST3_CATEGORIES SOURCES LINK TESTS TEST_RATES)
  cmake_parse_arguments(OFXP "${options}" "${one_value}" "${multi_value}" ${ARGN})

  if(NOT OFXP_NAME OR NOT OFXP_PRODUCT_NAME OR NOT OFXP_PLUGIN_CODE)
    message(FATAL_ERROR "ofx_add_plugin: NAME, PRODUCT_NAME and PLUGIN_CODE are required")
  endif()
  string(LENGTH "${OFXP_PLUGIN_CODE}" _code_len)
  if(NOT _code_len EQUAL 4)
    message(FATAL_ERROR "ofx_add_plugin(${OFXP_NAME}): PLUGIN_CODE must be exactly 4 characters")
  endif()
  get_property(_codes GLOBAL PROPERTY OFX_PLUGIN_CODES)
  if("${OFXP_PLUGIN_CODE}" IN_LIST _codes)
    message(FATAL_ERROR "ofx_add_plugin(${OFXP_NAME}): PLUGIN_CODE ${OFXP_PLUGIN_CODE} is already used")
  endif()
  set_property(GLOBAL APPEND PROPERTY OFX_PLUGIN_CODES "${OFXP_PLUGIN_CODE}")

  if(NOT OFXP_VST3_CATEGORIES)
    set(OFXP_VST3_CATEGORIES Fx)
  endif()
  if(NOT OFXP_ENTRY)
    set(OFXP_ENTRY src/PluginEntry.cpp)
  endif()
  get_filename_component(_entry_abs "${OFXP_ENTRY}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  if(NOT EXISTS "${_entry_abs}")
    message(FATAL_ERROR "ofx_add_plugin(${OFXP_NAME}): entry point ${_entry_abs} not found")
  endif()

  if(NOT OFXP_SOURCES)
    file(GLOB OFXP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
  endif()
  set(_abs_sources)
  foreach(_s IN LISTS OFXP_SOURCES)
    get_filename_component(_s_abs "${_s}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    list(APPEND _abs_sources "${_s_abs}")
  endforeach()
  set(OFXP_SOURCES ${_abs_sources})
  list(REMOVE_ITEM OFXP_SOURCES "${_entry_abs}")

  # ---- plugin code library (also linked by the tests)
  set(_core ${OFXP_NAME}_core)
  add_library(${_core} STATIC ${OFXP_SOURCES})
  target_include_directories(${_core} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(${_core}
    PUBLIC
      ofx_gui ofx_core ofx_dsp ${OFXP_LINK}
    PRIVATE
      juce::juce_recommended_config_flags
      juce::juce_recommended_warning_flags)
  set_target_properties(${_core} PROPERTIES FOLDER "OfficinaFX/${OFXP_NAME}")

  # ---- JUCE plugin target
  if(OFX_COPY_AFTER_BUILD)
    set(_copy TRUE)
  else()
    set(_copy FALSE)
  endif()
  string(TOLOWER "${OFXP_NAME}" _name_lower)

  set(_midi_in FALSE)
  set(_midi_out FALSE)
  set(_instrument FALSE)
  if(OFXP_MIDI_INPUT OR OFXP_INSTRUMENT)
    set(_midi_in TRUE)
  endif()
  if(OFXP_MIDI_OUTPUT)
    set(_midi_out TRUE)
  endif()
  if(OFXP_INSTRUMENT)
    set(_instrument TRUE)
  endif()

  juce_add_plugin(${OFXP_NAME}
    COMPANY_NAME "OfficinaFX"
    BUNDLE_ID "org.officinafx.${_name_lower}"
    PLUGIN_MANUFACTURER_CODE Ofxs
    PLUGIN_CODE ${OFXP_PLUGIN_CODE}
    PRODUCT_NAME "${OFXP_PRODUCT_NAME}"
    DESCRIPTION "${OFXP_DESCRIPTION}"
    FORMATS ${OFX_PLUGIN_FORMATS}
    IS_SYNTH ${_instrument}
    NEEDS_MIDI_INPUT ${_midi_in}
    NEEDS_MIDI_OUTPUT ${_midi_out}
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${_copy}
    VST3_CATEGORIES ${OFXP_VST3_CATEGORIES}
    LV2URI "urn:officinafx:${_name_lower}")

  target_sources(${OFXP_NAME} PRIVATE "${_entry_abs}")

  target_compile_definitions(${OFXP_NAME} PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0) # otherwise MIDI plugins expose 2080 extra parameters

  target_link_libraries(${OFXP_NAME}
    PRIVATE
      ${_core}
      juce::juce_recommended_config_flags
      juce::juce_recommended_warning_flags
    PUBLIC
      ofx_juce)

  # LV2 bundle: "Officina X.lv2/Officina X.so", without the "lib" prefix of shared modules on Unix
  # (the manifest that JUCE writes names the file as it is).
  if(TARGET ${OFXP_NAME}_LV2)
    set_target_properties(${OFXP_NAME}_LV2 PROPERTIES PREFIX "")
  endif()

  # Linux: link the C++ runtime into the plugin, so that it does not depend on the libstdc++ of the
  # user's distribution, and export only the entry points of its format.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    foreach(_format IN ITEMS VST3 LV2)
      if(TARGET ${OFXP_NAME}_${_format})
        string(TOLOWER "${_format}" _format_lower)
        set(_map "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${_format_lower}-linux.map")
        target_link_options(${OFXP_NAME}_${_format} PRIVATE
          -static-libstdc++ -static-libgcc "LINKER:--version-script=${_map}")
        set_property(TARGET ${OFXP_NAME}_${_format} APPEND PROPERTY LINK_DEPENDS "${_map}")
      endif()
    endforeach()
  endif()

  # 32-bit Linux: JUCE names the bundle folder "i386-linux" (the VST3 specification), but the VST3 SDK
  # code that JUCE runs after the build (and SDK-based hosts) look for the machine name of uname,
  # "i686" in a 32-bit environment. A link with that name makes both find the plugin.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND TARGET ${OFXP_NAME}_VST3 AND JUCE_TARGET_ARCHITECTURE STREQUAL "i386")
    add_custom_command(TARGET ${OFXP_NAME}_VST3 PRE_LINK
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${OFXP_NAME}_VST3>"
      COMMAND ${CMAKE_COMMAND} -E create_symlink i386-linux "$<TARGET_FILE_DIR:${OFXP_NAME}_VST3>/../i686-linux"
      VERBATIM)
  endif()

  # ---- tests
  if(OFX_BUILD_TESTS)
    if(NOT OFXP_TESTS)
      file(GLOB OFXP_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    endif()
    if(OFXP_TESTS)
      ofx_add_test_executable(NAME ${OFXP_NAME}_tests SOURCES ${OFXP_TESTS}
        LINK ${_core} ${OFXP_LINK} RATES ${OFXP_TEST_RATES})
      set_target_properties(${OFXP_NAME}_tests PROPERTIES FOLDER "OfficinaFX/${OFXP_NAME}")
      target_include_directories(${OFXP_NAME}_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    endif()
    # VST3 and LV2 checks: load the finished bundle as a host (scripts/plugin_check). One process per
    # plugin and format, so that a crash fails only that test.
    if(TARGET plugin_check)
      if(TARGET ${OFXP_NAME}_VST3)
        add_test(NAME ${OFXP_NAME}_vst3
                 COMMAND plugin_check "$<GENEX_EVAL:$<TARGET_PROPERTY:${OFXP_NAME}_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
        set_tests_properties(${OFXP_NAME}_vst3 PROPERTIES TIMEOUT 120 LABELS vst3)
      endif()
      if(TARGET ${OFXP_NAME}_LV2)
        add_test(NAME ${OFXP_NAME}_lv2
                 COMMAND plugin_check "$<GENEX_EVAL:$<TARGET_PROPERTY:${OFXP_NAME}_LV2,JUCE_PLUGIN_ARTEFACT_FILE>>")
        set_tests_properties(${OFXP_NAME}_lv2 PROPERTIES TIMEOUT 120 LABELS lv2)
      endif()
    endif()
  endif()
endfunction()

# ofx_add_test_executable(NAME <target> SOURCES <files> [LINK <targets>] [RATES <hz> ...])
# Builds a test executable with the shared harness (libs/ofx_test, which supplies main()) and
# registers one CTest entry per sample rate: <NAME without _tests>_<rate>. The rate is passed
# as argv[1] and is read in the tests with ofxtest::sampleRate().
function(ofx_add_test_executable)
  cmake_parse_arguments(OFXT "" "NAME" "SOURCES;LINK;RATES" ${ARGN})
  if(NOT OFXT_RATES)
    set(OFXT_RATES 44100 96000)
  endif()
  add_executable(${OFXT_NAME} ${OFXT_SOURCES})
  target_link_libraries(${OFXT_NAME} PRIVATE ofx_test ${OFXT_LINK}
    juce::juce_recommended_config_flags)
  string(REGEX REPLACE "_tests$" "" _prefix "${OFXT_NAME}")
  foreach(_rate IN LISTS OFXT_RATES)
    add_test(NAME ${_prefix}_${_rate} COMMAND ${OFXT_NAME} ${_rate})
    set_tests_properties(${_prefix}_${_rate} PROPERTIES LABELS unit)
  endforeach()
endfunction()
