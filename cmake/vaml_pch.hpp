// vaml_pch.hpp — shared precompiled-header root, STD TIER (all lanes, all targets).
//
// S440 (Sprint 11) introduced precompiled headers for MSVC; this revision (PCH-2)
// extends it to every lane (MSVC + clang + gcc) and splits the header root into
// per-layer tiers so the hot VAML headers can be amortized too.
//
// TIERS (see cmake/pch.cmake for the full rationale + the layer->header map):
//   std          <- THIS FILE. Standard library only. Universally resolvable, so
//                   it is safe for EVERY target including vamlcc, which cannot
//                   see src/core/include (vaml-tools PRIVATE-links vaml-core).
//   core         <- vaml_pch_core.hpp      (std + all 204 core-layer headers)
//   tools        <- vaml_pch_tools.hpp     (core + vaml/tools/*)
//   presentation <- vaml_pch_presentation.hpp (core + vaml/presentation/*)
//   vulkan       <- vaml_pch_vulkan.hpp    (core + vaml/vulkan/*)
//   test         <- vaml_pch_test.hpp      (doctest + the test helpers; APPENDED
//                                            after a layer header, never alone)
//
// IMPORTANT (unchanged S440 rationale):
//   - PCH is a BUILD-SPEED optimization ONLY. It never changes observable
//     semantics: every TU is still compiled from its own .cpp under the same
//     strict policy (/W4 /WX on MSVC, -Wall -Wextra -Wpedantic -Werror on
//     clang/gcc). The PCH only amortizes the repeated include parse.
//   - A shared PCH header root may contain ONLY headers resolvable in EVERY
//     consuming target's context. That is why the tiers exist as separate files
//     rather than one union: vamlcc has no vaml include path at all.
//   - Headers whose macro expansion differs per target (the per-library
//     *_EXPORT tokens) are safe here ONLY because CMake builds ONE PCH per
//     target. Never share a PCH blob with REUSE_FROM — see cmake/pch.cmake.
//
// Frequency ranking below comes from a full-tree scan (548 TUs, build dirs
// excluded); the `// N` comments are the real #include hit counts, so the set is
// evidence-driven rather than folklore.
//
// DELIBERATELY ABSENT (do not "helpfully" add these):
//   <iostream>  — libstdc++/MSVC end it with a namespace-scope
//                 `static ios_base::Init __ioinit;`, so putting it in a PCH
//                 injects a static initializer into EVERY TU. It has 2 direct
//                 users in this tree, and they can include it themselves.
//   <regex>     — 0 hits, and the single most expensive header in libstdc++.
//   <random> <valarray> <complex> — 0-1 hits, expensive.
//   <X11/*>, <windows.h>, <GLFW/glfw3native.h> — these #define Bool/None/Status/
//                 Success/Above/Below/Complex/Pixel (X11) and min/max/near/far
//                 (Win32) as macros. In a PCH that macro carpet-bombs the whole
//                 tree. This is the classic reason PCH experiments get reverted.
//   <bits/stdc++.h> — GCC-only, and drags in everything listed above.
#ifndef VAML_PCH_HPP
#define VAML_PCH_HPP

// --- Tier 0: metaprogramming primitives (cheap, parsed everywhere) ----------
#include <cstddef>                      // 244
#include <cstdint>                      // 291
#include <limits>                       // 179
#include <new>                          //  3
#include <type_traits>                  //  20
#include <utility>                      // 261
#include <version>                      //  1
#include <compare>                      //  2
#include <initializer_list>             //  4

// --- Tier 1: containers + strings (the dominant repeated parse) -------------
#include <vector>                       // 482
#include <string>                       // 335
#include <memory>                       // 304
#include <string_view>                  // 148
#include <unordered_set>                //  38
#include <unordered_map>                //  15
#include <array>                        //  10
#include <map>                          //   7
#include <optional>                     //  24
#include <set>                          //   3
#include <deque>                        //   2
#include <tuple>                        //   2
#include <variant>                      //   1
#include <list>                         //   1

// --- Tier 2: algorithms + numerics ------------------------------------------
#include <cmath>                        // 216
#include <algorithm>                    // 214
#include <functional>                   //  44
#include <charconv>                     //   8
#include <numeric>                      //   1
#include <iterator>                     //   1

// --- Tier 3: diagnostics ----------------------------------------------------
#include <stdexcept>                    //  37
#include <exception>                    //   5
#include <cassert>                      //   4
#include <typeinfo>                     //   4
#include <system_error>                 //   3

// --- Tier 4: C library facades ----------------------------------------------
#include <cstring>                      //  24
#include <cstdio>                       //  20
#include <cstdlib>                      //  17
#include <cctype>                       //   7
#include <cerrno>                       //   1
#include <cinttypes>                    //   1
#include <climits>                      //   1
#include <csignal>                      //   1
#include <cfloat>                       //   1
#include <ctime>                        //   1
#include <cstdarg>                      //   1

// --- Tier 5: streams. Expensive, but <sstream>/<fstream> are 20 hits each. --
// NOTE: <iostream> is intentionally NOT included (see the header comment).
#include <sstream>                      //  20
#include <fstream>                      //  20
#include <iosfwd>                       //   6
#include <iomanip>                      //   1
#include <locale>                       //   1
#include <streambuf>                    //   1

// --- Tier 5b: concurrency ---------------------------------------------------
#include <thread>                       //  13
#include <atomic>                       //  13
#include <mutex>                        //   5
#include <condition_variable>           //   3
#include <future>                       //   3
#include <shared_mutex>                 //   1

// --- Tier 6: guarded modern library (toolchain-dependent availability) ------
// A PCH that fails to compile on one lane is worse than no PCH, so every
// post-C++17 header is probed rather than assumed (the Ubuntu lane is clang +
// libstdc++, whose version tracks the host GCC, not the clang version).
#if defined(__has_include)
#  if __has_include(<span>)
#    include <span>                    //  31
#  endif
#  if __has_include(<bit>)
#    include <bit>                     //   1
#  endif
#  if __has_include(<memory_resource>)
#    include <memory_resource>         //   2
#  endif
#  if __has_include(<concepts>)
#    include <concepts>                //   2
#  endif
#  if __has_include(<ranges>)
#    include <ranges>                  //   1
#  endif
#  if __has_include(<numbers>)
#    include <numbers>                 //   1
#  endif
#  if __has_include(<source_location>)
#    include <source_location>         //   2
#  endif
   // C++23-only: __has_include() is NOT sufficient. MSVC's <expected> and
   // <stacktrace> are present in C++20 mode but emit STL4038, which /WX turns
   // into a hard error inside the PCH TU. Gate on language level as well.
#  if __cplusplus > 202002L
#    if __has_include(<expected>)
#      include <expected>              //   2
#    endif
#    if __has_include(<stacktrace>)
#      include <stacktrace>            //   0  (cheap; future-proofing)
#    endif
#  endif
#  if __has_include(<format>)
#    include <format>                  //   2  (very heavy; probed on purpose)
#  endif
#  if __has_include(<filesystem>)
#    include <filesystem>              //   1  (very heavy; probed on purpose)
#  endif
#endif

#endif // VAML_PCH_HPP
