// Included by the compiler before every source that uses the model library (see CMakeLists.txt): lets it build with the
// old Linux toolchains without changing its files. OfficinaFX, GPLv3.
#pragma once

#if defined(__linux__)
 // glibc before 2.28: <sys/types.h> defines the macros major() and minor(), names of members of nam::Version.
 #include <sys/types.h>
 #undef major
 #undef minor

 // GCC 8 takes -std=c++2a but has no char8_t: the JSON library has to stay on its C++17 code.
 #if defined(__GNUC__) && ! defined(__clang__) && __GNUC__ < 9
  #define JSON_HAS_CPP_11
  #define JSON_HAS_CPP_14
  #define JSON_HAS_CPP_17
 #endif
#endif
