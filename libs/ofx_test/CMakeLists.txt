# Shared test harness (header-only helpers + the main() of every test executable).
# Test executables link `ofx_test`; it supplies main(), so test files only contain OFX_TEST(...) cases.
add_library(ofx_test INTERFACE)
add_library(ofx::test ALIAS ofx_test)
target_include_directories(ofx_test INTERFACE include)
target_sources(ofx_test INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/OfxTestMain.cpp")
target_link_libraries(ofx_test INTERFACE ofx_core ofx_dsp ofx_juce)
