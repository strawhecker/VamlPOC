# ============================================================================
# VAML — shared precompiled-header module
#   S440 (Sprint 11): MSVC-only std-tier PCH.
#   PCH-2:            all lanes (MSVC / clang / gcc) + per-layer header tiers.
#
# Build-speed optimization ONLY. Every TU is still compiled from its own .cpp
# under the same strict policy (/W4 /WX on MSVC, -Wall -Wextra -Wpedantic
# -Werror on clang/gcc); the PCH only amortizes the repeated include parse.
# Semantics-neutral by construction, so it is safe to A/B with -DVAML_ENABLE_PCH=OFF.
#
# WHY LAYER TIERS (the S440 "std-only" rule, generalized):
# The original module was std-only because a shared PCH header must be resolvable
# in EVERY consuming target's context — and vamlcc (the tool executable) links
# vaml-tools, whose PRIVATE link to vaml-core does NOT propagate vaml-core's
# include dirs, so vamlcc cannot see <vaml/...> at all. Rather than keep the whole
# tree on the slow path, the header root is split per layer and each target picks
# the tier it can actually see:
#
#   std          cmake/vaml_pch.hpp               every target (incl. vamlcc)
#   core         cmake/vaml_pch_core.hpp          vaml-core, vaml-tools, tests
#   tools        cmake/vaml_pch_tools.hpp         vaml-tools, vaml-tools-tests
#   presentation cmake/vaml_pch_presentation.hpp  vaml-presentation, its tests
#   vulkan       cmake/vaml_pch_vulkan.hpp        vaml-vulkan, wsi + vulkan tests
#   test         cmake/vaml_pch_test.hpp          EMITTED BEFORE the layer tier for
#                                                 test executables (doctest); the
#                                                 one IMPLEMENT_WITH_MAIN TU per
#                                                 target is PCH-exempt (see below)
#
# WHY NOT REUSE_FROM (important):
# REUSE_FROM shares ONE compiled PCH blob between targets and therefore demands
# byte-identical compile definitions. Our targets deliberately differ: each
# library has its own generated *_EXPORT macro (dllexport while building the
# library, dllimport in every consumer), the layers tag themselves, and the apps
# add their own defines. GCC silently ignores a mismatched PCH (-Winvalid-pch is
# off by default), which would turn the whole optimization into a no-op with no
# error at all; clang hard-errors. So each target compiles its own PCH copy from
# the shared header (~0.3-0.8 s per target) and every expansion is correct.
#
# LAYER SELECTION (in order of precedence):
#   1. an explicit LAYER argument to vaml_apply_pch()
#   2. the target property VAML_PCH_LAYER (set by vaml_add_library)
#   3. inference from the target name (test executables + wsi apps)
#   4. "std"  — the always-safe fallback for anything unrecognized
#
# OPTIONS:
#   VAML_ENABLE_PCH   (default ON)  master switch; OFF = classic path, no PCH
#   VAML_PCH_LAYERED  (default ON)  OFF = std tier everywhere (the S440 behavior,
#                                   for the inner loop while churning core headers,
#                                   or to bisect a lane when a layer tier breaks)
#
# NOTE: this file is included from INSIDE vaml_apply_compiler_policy(), so it must
# never `return()` at file scope — that would return from the CALLER's function
# and silently skip the warning policy. Idempotency is done by wrapping the
# definitions in `if(NOT COMMAND ...)`.
# ============================================================================

if(NOT COMMAND vaml_apply_pch)

    option(VAML_ENABLE_PCH "Enable shared precompiled headers (build speed only)" ON)
    option(VAML_PCH_LAYERED "Use per-layer PCH tiers instead of the std tier alone" ON)

    # vaml_pch_tier_header(<tier> <out_var>)
    # Resolve a tier name to its absolute header path. Fails loudly on an unknown
    # tier (a typo must not silently degrade to no PCH).
    function(vaml_pch_tier_header tier out_var)
        set(_dir "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
        if(tier STREQUAL "std")
            set(_file "${_dir}/vaml_pch.hpp")
        elseif(tier STREQUAL "core")
            set(_file "${_dir}/vaml_pch_core.hpp")
        elseif(tier STREQUAL "tools")
            set(_file "${_dir}/vaml_pch_tools.hpp")
        elseif(tier STREQUAL "presentation")
            set(_file "${_dir}/vaml_pch_presentation.hpp")
        elseif(tier STREQUAL "vulkan")
            set(_file "${_dir}/vaml_pch_vulkan.hpp")
        elseif(tier STREQUAL "test")
            set(_file "${_dir}/vaml_pch_test.hpp")
        else()
            message(FATAL_ERROR
                "vaml_pch_tier_header: unknown tier '${tier}' "
                "(expected std|core|tools|presentation|vulkan|test)")
        endif()
        if(NOT EXISTS "${_file}")
            message(FATAL_ERROR "vaml_pch_tier_header: PCH header not found: ${_file}")
        endif()
        set(${out_var} "${_file}" PARENT_SCOPE)
    endfunction()

    # vaml_pch_infer_tier(<target> <out_var>)
    # Name-based fallback for targets that do not carry VAML_PCH_LAYER (the test
    # executables + the wsi apps, which are plain add_executable() and not created
    # by vaml_add_library). Order matters: the most specific token wins, and
    # "tools" must be tested before "core" is even considered.
    function(vaml_pch_infer_tier target out_var)
        set(_tier "std")
        if(target MATCHES "vulkan|wsi")
            set(_tier "vulkan")
        elseif(target MATCHES "presentation")
            set(_tier "presentation")
        elseif(target MATCHES "tools")
            set(_tier "tools")
        elseif(target MATCHES "core")
            set(_tier "core")
        endif()
        set(${out_var} "${_tier}" PARENT_SCOPE)
    endfunction()

    # vaml_apply_pch(<target> [LAYER <tier>])
    # Called from vaml_apply_compiler_policy() so every target that opts into the
    # strict policy also opts into the PCH — one place, no per-target wiring.
    function(vaml_apply_pch target)
        if(NOT VAML_ENABLE_PCH)
            return()
        endif()
        if(NOT TARGET ${target})
            message(FATAL_ERROR "vaml_apply_pch: no such target '${target}'")
        endif()

        cmake_parse_arguments(_pch "" "LAYER" "" ${ARGN})
        set(_tier "")
        if(_pch_LAYER)
            set(_tier "${_pch_LAYER}")
        else()
            get_target_property(_tier "${target}" VAML_PCH_LAYER)
            if(NOT _tier)
                vaml_pch_infer_tier("${target}" _tier)
            endif()
        endif()

        # VAML_PCH_LAYERED=OFF collapses every target to the std tier: the
        # universally-safe header root. This is the bisect lever and the
        # inner-loop lever (core tier makes the whole core layer one
        # all-or-nothing invalidation unit — see vaml_pch_core.hpp).
        if(NOT VAML_PCH_LAYERED)
            set(_tier "std")
        endif()

        # Test executables get the doctest tier FIRST, the layer tier second.
        #
        # ORDER IS LOAD-BEARING. target_precompile_headers() accumulates and the
        # generated cmake_pch.hxx #includes the entries in call order. SHOULD /
        # SHOULD_REQUIRE are defined at src/core/include/vaml/assert/Shouldly.h:915
        # ONLY under `#ifdef DOCTEST_LIBRARY_INCLUDED`, and that header is served
        # to the core tier (Shouldly.h is in vaml_pch_core.hpp). If the layer tier
        # were emitted first, Shouldly.h's include guard would lock with doctest
        # still absent; the later doctest include would then define nothing and
        # every test TU would fail with C3861 'SHOULD': identifier not found.
        # So: doctest header -> layer header. See the comment in Shouldly.h:911.
        if(target MATCHES "-tests$")
            vaml_pch_tier_header("test" _test_header)
            target_precompile_headers(${target} PRIVATE "${_test_header}")
            vaml_pch_tier_header("${_tier}" _header)
            target_precompile_headers(${target} PRIVATE "${_header}")
            message(STATUS "VAML PCH: ${target} <- test + ${_tier}")

            # THE doctest IMPLEMENTATION TU IS PCH-EXEMPT. LOAD-BEARING.
            #
            # Exactly one TU per test target supplies doctest's implementation,
            # and it does so with a SOURCE-LEVEL define before the include:
            #
            #     #define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
            #     #include <doctest/doctest.h>
            #
            # A PCH is emitted as a FORCED include (/FI and -include) that lands
            # BEFORE the TU's first line, so with doctest in the test tier that
            # TU's `#include <doctest/doctest.h>` hits an already-satisfied
            # include guard: the guarded implementation block is skipped and the
            # define has no effect. Result is a link wall — every doctest::*
            # symbol (String, Approx, ResultBuilder, regTest, ...) plus doctest's
            # own main() comes up unresolved, in every test target at once.
            #
            # SKIP_PRECOMPILE_HEADERS on these three sources (smoke_test.cpp is
            # shared by vaml-core-tests and vaml-tools-tests, so one entry covers
            # both) restores the classic path for the implementation TU only:
            # it parses doctest once the ordinary way, all other TUs take it from
            # the PCH. Same net win, and the define actually takes effect.
            foreach(_pch_impl_tu
                    "${CMAKE_CURRENT_SOURCE_DIR}/smoke_test.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/PlatformWindow_test.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/PresentationTestMain.cpp"
                    "${CMAKE_CURRENT_SOURCE_DIR}/GpuTestMain.cpp")
                if(EXISTS "${_pch_impl_tu}")
                    set_source_files_properties("${_pch_impl_tu}"
                        PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
                endif()
            endforeach()
        else()
            vaml_pch_tier_header("${_tier}" _header)
            target_precompile_headers(${target} PRIVATE "${_header}")
            message(STATUS "VAML PCH: ${target} <- ${_tier}")
        endif()
    endfunction()

endif()
