cmake_minimum_required(VERSION 3.22)

project(OfficinaFX VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Every target (JUCE in ofx_juce, the shared libraries, the plugins) keeps its symbols hidden: a plugin
# exports only its VST3 or LV2 entry points. Otherwise, on macOS, dyld merges the plugin's weak JUCE symbols
# with those of a host that also contains JUCE, and the two copies mix their data (for example a
# String freed by the other copy's allocator: a crash seen with the VST3 check and the Parametric EQ).
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(OFX_COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" OFF)
option(OFX_BUILD_TESTS "Build the test executables" ON)
option(OFX_BUILD_LIB_TESTS "Also build the shared library tests (libs/*/tests) when OFX_ONLY is set" OFF)
set(OFX_ONLY "" CACHE STRING
    "Semicolon list of plugin folder names (plugins/<Name>) to configure; empty = all plugins")
set(OFX_EXTRA_PLUGINS "" CACHE STRING
    "Semicolon list of extra plugin directories (outside plugins/) to configure, e.g. templates/PluginTemplate")
set(OFX_JUCE_DIR "" CACHE PATH
    "Optional path of an existing JUCE 7.0.12 source tree (avoids downloading it again)")

# 32-bit x86: use SSE2 for all floating point math (JUCE included), like 64-bit code does, and
# realign the stack because 32-bit hosts may call the plugin with only 4-byte alignment.
if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86|X86|AMD64|x86_64)$")
  if(MSVC)
    add_compile_options(/arch:SSE2)
  else()
    add_compile_options(-msse2 -mfpmath=sse -mstackrealign)
  endif()
endif()

# ---------------------------------------------------------------- JUCE 7.0.12 (GPLv3)
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
if(NOT OFX_JUCE_DIR AND NOT FETCHCONTENT_SOURCE_DIR_JUCE
   AND EXISTS "${CMAKE_SOURCE_DIR}/build/_deps/juce-src/CMakeLists.txt"
   AND NOT "${CMAKE_BINARY_DIR}" STREQUAL "${CMAKE_SOURCE_DIR}/build")
  # Reuse the copy already fetched by the default build folder (read-only use).
  set(OFX_JUCE_DIR "${CMAKE_SOURCE_DIR}/build/_deps/juce-src")
endif()
if(OFX_JUCE_DIR)
  set(FETCHCONTENT_SOURCE_DIR_JUCE "${OFX_JUCE_DIR}" CACHE PATH "" FORCE)
endif()
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 7.0.12
  GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- plugin formats
# VST3 and LV2 (no Standalone, AU, VST2 or CLAP). The scripts can build only one of the two
# (--format vst3|lv2): they always pass this variable, so a single-format build does not stay in the cache.
set(OFX_PLUGIN_FORMATS "VST3;LV2" CACHE STRING "Plugin formats to build: VST3, LV2 or VST3;LV2")
if(NOT OFX_PLUGIN_FORMATS)
  message(FATAL_ERROR "OFX_PLUGIN_FORMATS is empty: use VST3, LV2 or VST3;LV2")
endif()
foreach(_format IN LISTS OFX_PLUGIN_FORMATS)
  if(NOT _format MATCHES "^(VST3|LV2)$")
    message(FATAL_ERROR "OFX_PLUGIN_FORMATS: unknown format '${_format}' (use VST3, LV2 or VST3;LV2)")
  endif()
endforeach()

include(cmake/OfxJuce.cmake)   # compiles the JUCE modules once into the static library ofx_juce
include(cmake/OfxPlugin.cmake) # ofx_add_plugin(), ofx_add_plugin_tests()

if(OFX_BUILD_TESTS)
  enable_testing() # must come before the subdirectories that register tests
endif()

add_subdirectory(libs/ofx_dsp)
add_subdirectory(libs/ofx_core)
add_subdirectory(libs/ofx_gui)
# ofx_rig needs two more libraries (NAM Core and Eigen, downloaded when configuring): a partial build
# adds it only if one of its plugins links it, so building e.g. only Delay does not download them.
set(_ofx_need_rig TRUE)
if(OFX_ONLY AND NOT OFX_BUILD_LIB_TESTS)
  set(_ofx_need_rig FALSE)
  set(_ofx_partial_dirs ${OFX_EXTRA_PLUGINS})
  foreach(_name IN LISTS OFX_ONLY)
    list(APPEND _ofx_partial_dirs "plugins/${_name}")
  endforeach()
  foreach(_dir IN LISTS _ofx_partial_dirs)
    get_filename_component(_abs "${_dir}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    if(EXISTS "${_abs}/CMakeLists.txt")
      file(STRINGS "${_abs}/CMakeLists.txt" _rig_lines REGEX "ofx_rig")
      if(_rig_lines)
        set(_ofx_need_rig TRUE)
      endif()
    endif()
  endforeach()
endif()
if(_ofx_need_rig)
  add_subdirectory(libs/ofx_rig)
endif()

if(OFX_BUILD_TESTS)
  add_subdirectory(libs/ofx_test)
  add_subdirectory(scripts/plugin_check) # host-side checker used by the <Name>_vst3 and <Name>_lv2 tests
endif()

# ---------------------------------------------------------------- plugin auto-discovery
# Every plugins/<Name>/CMakeLists.txt is added; nothing here ever needs editing for a new plugin.
file(GLOB _ofx_candidates RELATIVE "${CMAKE_SOURCE_DIR}/plugins" "${CMAKE_SOURCE_DIR}/plugins/*")
set(_ofx_plugin_dirs)
foreach(_name IN LISTS _ofx_candidates)
  if(EXISTS "${CMAKE_SOURCE_DIR}/plugins/${_name}/CMakeLists.txt")
    list(APPEND _ofx_plugin_dirs "${_name}")
  endif()
endforeach()

if(OFX_ONLY)
  foreach(_name IN LISTS OFX_ONLY)
    if(NOT _name IN_LIST _ofx_plugin_dirs)
      message(FATAL_ERROR "OFX_ONLY: plugins/${_name}/CMakeLists.txt does not exist")
    endif()
  endforeach()
endif()

foreach(_name IN LISTS _ofx_plugin_dirs)
  if(OFX_ONLY AND NOT _name IN_LIST OFX_ONLY)
    continue()
  endif()
  message(STATUS "OfficinaFX plugin: ${_name}")
  add_subdirectory("plugins/${_name}")
endforeach()

foreach(_dir IN LISTS OFX_EXTRA_PLUGINS)
  get_filename_component(_abs "${_dir}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
  get_filename_component(_leaf "${_abs}" NAME)
  message(STATUS "OfficinaFX extra plugin: ${_leaf}")
  add_subdirectory("${_abs}" "extra/${_leaf}")
endforeach()
