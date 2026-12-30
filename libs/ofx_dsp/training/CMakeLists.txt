# OfficinaFX - tools of the training of the note classifier (not part of the plugin build). GPLv3.
# cmake -S . -B b && cmake --build b --config Release
cmake_minimum_required(VERSION 3.22)
project(poly_training CXX)
set(CMAKE_CXX_STANDARD 20)
set(R ${CMAKE_CURRENT_SOURCE_DIR}/..)
add_executable(feat features.cpp)
target_include_directories(feat PRIVATE ${R}/include ${R}/src)
foreach(tool track trackdump)
  add_executable(${tool} track.cpp ${R}/src/PolyPitchDetector.cpp)
  target_include_directories(${tool} PRIVATE ${R}/include ${R}/src)
endforeach()
target_compile_definitions(trackdump PRIVATE OFX_POLY_DUMP)
