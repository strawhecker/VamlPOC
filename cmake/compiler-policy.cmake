# ============================================================================
# VAML — shared compiler / warning policy module  (S002)
# Extracted verbatim from the S001 top-level definition so every target (core,
# vulkan, tools, app) applies identical strict flags. No flag semantics changed.
#
# Governing docs: docs/adr/ADR-LOG.md (ADR-004 warning policy, ADR-007 CMake).
# The "policy centralized here" note from S001 continues to hold — this module
# IS that single home.
# ============================================================================

# Warning policy is read at policy-application time so a preset can still
# override it. Default: warnings-as-errors ON (same default as S001).
if(NOT DEFINED VAML_WARNINGS_AS_ERRORS)
    set(VAML_WARNINGS_AS_ERRORS ON CACHE BOOL "Treat warnings as errors")
endif()

function(vaml_apply_compiler_policy target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4                      # Level 4 warnings (project-wide standard)
            /permissive-             # strict standards conformance
            /EHsc                    # C++ exceptions, extern "C" nothrow
            /Zc:preprocessor         # conformant preprocessor
            /Zc:__cplusplus          # correct __cplusplus value
        )
        if(VAML_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
        # Suppress benign MSVC noise that is not real conformance issues.
        target_compile_options(${target} PRIVATE /wd4100)   # unreferenced formal (managed per-site)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic
        )
        if(VAML_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    # S440 (Sprint 11) -> PCH-2: shared precompiled header (build-speed ONLY).
    # Every target that applies the shared policy ALSO gets a shared PCH TIER, so
    # libraries + test executables amortize the repeated include parse on EVERY
    # lane (MSVC, clang, gcc) — not just msvc-debug. The tier is selected from the
    # target's VAML_PCH_LAYER property (set by vaml_add_library) or inferred from
    # the target name; see cmake/pch.cmake for the tier table + the REUSE_FROM
    # prohibition. Semantics-neutral (parse amortization only): the PCH TU is held
    # to the same /W4 /WX (or -Wall -Wextra -Wpedantic -Werror) bar.
    # -DVAML_ENABLE_PCH=OFF restores the classic path everywhere.
    # CMAKE_CURRENT_FUNCTION_LIST_DIR = the dir of THIS (compiler-policy) file,
    # which is where pch.cmake lives — NOT the caller's subdirectory.
    include(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/pch.cmake)
    vaml_apply_pch(${target})
endfunction()
