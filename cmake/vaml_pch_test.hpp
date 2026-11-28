// vaml_pch_test.hpp — shared precompiled-header root, TEST TIER.
//
// Emitted BEFORE the layer header for a test executable; never used alone, and
// never used by a library target. Order is load-bearing: Shouldly.h defines
// SHOULD/SHOULD_REQUIRE only under `#ifdef DOCTEST_LIBRARY_INCLUDED`, so doctest
// must already be in the PCH when the layer tier reaches Shouldly.h.
//
// WHY THIS IS A SEPARATE TIER: doctest is included by ~296 TUs in test/unit. It
// is not a library surface, so it has no business in a shipping-library PCH, but
// it is the single largest repeated parse in the test build.
//
// DOCTEST_CONFIG_IMPLEMENT IS DELIBERATELY ABSENT. That macro must appear in
// exactly ONE translation unit (the target's doctest main — see smoke_test.cpp /
// PresentationTestMain.cpp). Putting it in a PCH would place the implementation
// in every TU of the target: an ODR violation that duplicates the test registry
// and typically shows up as every test case running twice (or vanishing).
// Only the bare declaration header is included here.
//
// vaml_test_stringmakers.h is OPTIONAL here: the unit-test TUs reach it with a
// file-relative `#include "vaml_test_stringmakers.h"`, so it is not on every test
// target's include path (vaml-presentation-tests, for one, cannot see test/unit).
// __has_include keeps this PCH valid for every test target instead of only the
// ones that happen to have test/unit on the path. Its parse cost is minor; the
// doctest win is the point of this tier.
//
// WARNING SUPPRESSION: doctest lives under ${VAML_DEPS_DIR}, which every test
// target adds as a SYSTEM include dir (and /external:W0 on MSVC, -Wno-#warnings
// on clang for the <ciso646> #warning family). That routing applies to the PCH
// compile too, so upstream doctest noise still cannot fail our strict bar.
#ifndef VAML_PCH_TEST_HPP
#define VAML_PCH_TEST_HPP

#include "doctest/doctest.h"

#if defined(__has_include)
#  if __has_include("vaml_test_stringmakers.h")
#    include "vaml_test_stringmakers.h"
#  endif
#endif

#endif // VAML_PCH_TEST_HPP
