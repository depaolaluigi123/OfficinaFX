file(GLOB OFX_GUI_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(ofx_gui STATIC ${OFX_GUI_SOURCES})
add_library(ofx::gui ALIAS ofx_gui)

target_include_directories(ofx_gui PUBLIC include)

target_link_libraries(ofx_gui
  PUBLIC
    ofx_core
    ofx_dsp
    ofx_juce
  PRIVATE
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
set_target_properties(ofx_gui PROPERTIES FOLDER "OfficinaFX/libs")

if(OFX_BUILD_TESTS AND (NOT OFX_ONLY OR OFX_BUILD_LIB_TESTS))
  file(GLOB OFX_GUI_TESTS CONFIGURE_DEPENDS tests/*.cpp)
  ofx_add_test_executable(NAME ofx_gui_tests SOURCES ${OFX_GUI_TESTS} LINK ofx_gui)
  set_target_properties(ofx_gui_tests PROPERTIES FOLDER "OfficinaFX/libs")
endif()
