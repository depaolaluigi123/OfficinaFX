file(GLOB OFX_DSP_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(ofx_dsp STATIC ${OFX_DSP_SOURCES})
add_library(ofx::dsp ALIAS ofx_dsp)
target_include_directories(ofx_dsp PUBLIC include)
target_compile_features(ofx_dsp PUBLIC cxx_std_20)
# Only Oversampler.h and TempoSync.h use JUCE; everything else is plain C++.
target_link_libraries(ofx_dsp
  PUBLIC ofx_juce
  PRIVATE juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
set_target_properties(ofx_dsp PROPERTIES FOLDER "OfficinaFX/libs")

if(OFX_BUILD_TESTS AND (NOT OFX_ONLY OR OFX_BUILD_LIB_TESTS))
  file(GLOB OFX_DSP_TESTS CONFIGURE_DEPENDS tests/*.cpp)
  ofx_add_test_executable(NAME ofx_dsp_tests SOURCES ${OFX_DSP_TESTS} LINK ofx_dsp)
  set_target_properties(ofx_dsp_tests PROPERTIES FOLDER "OfficinaFX/libs")
endif()
