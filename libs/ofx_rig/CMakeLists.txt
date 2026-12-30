# ofx_rig: what the guitar and bass plugins (NeuralAmp, RigChain) share: neural model and impulse response slots,
# tone stack, knob laws, reverb, resampler.
include(FetchContent)

set(OFX_NAM_DIR "" CACHE PATH "Optional existing NeuralAmpModelerCore v0.6.2 source tree (avoids downloading it)")
set(OFX_EIGEN_DIR "" CACHE PATH "Optional existing Eigen source tree (avoids downloading it)")

# Both libraries are only sources here (SOURCE_SUBDIR points nowhere, so their own CMake files are not used),
# pinned by commit.
function(ofx_rig_source name dir repository commit result)
  if(dir)
    if(NOT IS_DIRECTORY "${dir}")
      message(FATAL_ERROR "ofx_rig: ${name} folder '${dir}' does not exist")
    endif()
    set(${result} "${dir}" PARENT_SCOPE)
    return()
  endif()
  FetchContent_Declare(${name}
    GIT_REPOSITORY ${repository}
    GIT_TAG ${commit}
    GIT_SUBMODULES ""
    SOURCE_SUBDIR ofx-sources-only)
  FetchContent_MakeAvailable(${name})
  FetchContent_GetProperties(${name} SOURCE_DIR _source)
  set(${result} "${_source}" PARENT_SCOPE)
endfunction()

ofx_rig_source(ofx_nam_core "${OFX_NAM_DIR}" https://github.com/sdatkinson/NeuralAmpModelerCore.git
               c52bc01c510fefeb466b674a6f4441719f690177 _nam)
ofx_rig_source(ofx_eigen "${OFX_EIGEN_DIR}" https://gitlab.com/libeigen/eigen.git
               bc3b39870ecb690a623a3f49149a358b95c5781d _eigen)
if(NOT EXISTS "${_nam}/NAM/get_dsp.cpp")
  message(FATAL_ERROR "ofx_rig: '${_nam}' is not a NeuralAmpModelerCore source tree")
endif()
if(NOT EXISTS "${_eigen}/Eigen/Dense")
  message(FATAL_ERROR "ofx_rig: '${_eigen}' is not an Eigen source tree")
endif()

file(GLOB _nam_sources "${_nam}/NAM/*.cpp" "${_nam}/NAM/wavenet/*.cpp" "${_nam}/NAM/standard/a2/*.cpp")
add_library(ofx_nam STATIC ${_nam_sources})
target_include_directories(ofx_nam SYSTEM PUBLIC "${_nam}" "${_nam}/Dependencies/nlohmann" "${_eigen}")
target_compile_features(ofx_nam PUBLIC cxx_std_20)
target_compile_definitions(ofx_nam PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT EIGEN_MPL2_ONLY
  PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
if(MSVC)
  target_compile_options(ofx_nam PRIVATE /w /bigobj)
else()
  target_compile_options(ofx_nam PRIVATE -w)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_compile_options(ofx_nam PUBLIC "SHELL:-include \"${CMAKE_CURRENT_SOURCE_DIR}/cmake/OldToolchains.h\"")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    target_link_libraries(ofx_nam PUBLIC stdc++fs) # GCC 8 keeps std::filesystem in a library of its own
  endif()
endif()
set_target_properties(ofx_nam PROPERTIES FOLDER "OfficinaFX/libs")

file(GLOB _rig_sources CONFIGURE_DEPENDS src/*.cpp)
add_library(ofx_rig STATIC ${_rig_sources})
add_library(ofx::rig ALIAS ofx_rig)
target_include_directories(ofx_rig PUBLIC include)
# ofx_nam is private: only NamEngine.cpp sees the model library and Eigen.
target_link_libraries(ofx_rig
  PUBLIC ofx_dsp ofx_core ofx_gui
  PRIVATE ofx_nam juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
set_target_properties(ofx_rig PROPERTIES FOLDER "OfficinaFX/libs")

if(OFX_BUILD_TESTS AND (NOT OFX_ONLY OR OFX_BUILD_LIB_TESTS))
  file(GLOB _rig_tests CONFIGURE_DEPENDS tests/*.cpp)
  ofx_add_test_executable(NAME ofx_rig_tests SOURCES ${_rig_tests} LINK ofx_rig)
  set_target_properties(ofx_rig_tests PROPERTIES FOLDER "OfficinaFX/libs")
endif()
