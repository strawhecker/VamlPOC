# ============================================================================
# VAML — artifact model module  (S003)
# Single home for HOW VAML libraries are produced: static (default, a build-model
# preference for determinism + whole-program optimization/LTO, NOT IP hiding per
# ADR-003) or shared (consumer opt-in via VAML_BUILD_SHARED=ON), with a
# generated export header for each library and the ADR-011 layer rule enforced
# by CMake (NOT by convention).
#
# Governing docs: docs/adr/ADR-LOG.md (ADR-003 distribution, ADR-007 CMake,
# ADR-011 layer rule); docs/roadmap.md (S003). Policy application reuses
# vaml_apply_compiler_policy() from cmake/compiler-policy.cmake (S002).
# ============================================================================

include(GenerateExportHeader)

# --- Distribution model: consumer chooses shared/static; static is default. ---
# [ADR-003] Default STATIC = a build-model preference (no-DLL local determinism +
# whole-program optimization/LTO), NOT IP hiding: this MIT-public lib has no IP to
# protect. Consumers opt into shared via VAML_BUILD_SHARED=ON. Turning VAML_BUILD_SHARED=ON switches every library produced by
# vaml_add_library() (core, vulkan, tools) to a shared library in one move.
option(VAML_BUILD_SHARED "Build VAML libraries as SHARED (dll/so); default OFF = static libs" OFF)

# Resolve the effective artifact model once and log it (S008 gate: makes the
# static-by-default provable from configure output, no hard failure).
if(VAML_BUILD_SHARED)
    set(VAML_ARTIFACT_MODEL "SHARED")
else()
    set(VAML_ARTIFACT_MODEL "STATIC")
endif()
message(STATUS "VAML artifact model: ${VAML_ARTIFACT_MODEL} (default: static — build-model preference per ADR-003, not IP hiding)")

# Include-surface convention (S008 gate): internal implementation headers live
# under src/<lib>/src; ONLY the public API lives under src/<lib>/include/vaml/<lib>.
# No internal header may be placed in a public include root. See docs/roadmap.md.

# Map a target name to its canonical output name (vaml-core, vaml-vulkan, ...).
function(vaml_artifact_output_name target_name out_var)
    set(${out_var} "vaml-${target_name}" PARENT_SCOPE)
endfunction()

# Map a library display name (core/vulkan/tools) to the macro prefix for the
# generated export header token (VAML_CORE/VAML_VULKAN/VAML_TOOLS).
function(vaml_artifact_export_prefix lib_name out_var)
    string(TOUPPER "${lib_name}" _up)
    set(${out_var} "VAML_${_up}" PARENT_SCOPE)
endfunction()

# ============================================================================
# vaml_add_library(<lib_name> [sources...])
# Creates the library target vaml-core/vaml-vulkan/vaml-tools for <lib_name>,
# honoring VAML_BUILD_SHARED, generating its export header, tagging its layer
# (for the ADR-011 guard) and applying the shared compiler/warning policy.
#
# It is the ONLY sanctioned way to create a VAML library target.
# ============================================================================
function(vaml_add_library lib_name)
    vaml_artifact_output_name("${lib_name}" _target)
    vaml_artifact_export_prefix("${lib_name}" _export_prefix)

    if(VAML_BUILD_SHARED)
        set(_kind SHARED)
    else()
        set(_kind STATIC)
    endif()

    add_library(${_target} ${_kind} ${ARGN})

    # Canonical artifact file name (drop the target prefix collision and pin
    # the vaml-* naming even if a target were later renamed).
    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "${_target}"
    )

    # Generated export header: the single per-library facade for symbol
    # visibility (build-model plumbing only). In STATIC builds VAML_<LIB>_EXPORT
    # expands to nothing (no DLL surface); in SHARED builds it becomes
    # dllexport/import. NOT IP hiding — ADR-003.
    vaml_artifact_export_header("${lib_name}" "${_target}" "${_export_prefix}")

    # Layer tag so vaml_validate_layer_rules() can enforce ADR-011 at configure
    # time (core/tools must never reach Vulkan/GLFW; only vulkan may).
    if(lib_name STREQUAL "core" OR lib_name STREQUAL "tools")
        set_target_properties(${_target} PROPERTIES VAML_LAYER "CORE")
        set_property(GLOBAL APPEND PROPERTY VAML_CORE_LIBRARIES "${_target}")
    elseif(lib_name STREQUAL "vulkan")
        set_target_properties(${_target} PROPERTIES VAML_LAYER "VULKAN")
    elseif(lib_name STREQUAL "presentation")
        # Sprint 4B (S173-S175): vaml-presentation — the OPTIONAL presentation/
        # composition framework ABOVE the primitives. It is a VULKAN-layer target
        # (it wraps vaml-vulkan: S167_1 + S166 + S165 + the S169 Device), but it is
        # deliberately NOT appended to VAML_CORE_LIBRARIES — so ADR-011's core-link
        # check never trips on it, and the framework stays OPTIONAL: not linking
        # vaml-presentation is the primitive-only (D.I.Y.) consumer. It never joins
        # the CORE aggregation, keeping core/tools strictly Vulkan-free.
        set_target_properties(${_target} PROPERTIES VAML_LAYER "VULKAN")
    else()
        message(FATAL_ERROR "vaml_add_library: unknown library name '${lib_name}' (expected core|vulkan|tools|presentation)")
    endif()

    # Shared compiler/warning policy (S002) — including /WX / -Werror.
    # PCH-2: which precompiled-header tier may this library be given? The tier
    # must only ever contain headers that are resolvable from THIS target's
    # include path, and it must respect ADR-011 (a CORE-layer target is never
    # handed the Vulkan tier). See cmake/pch.cmake for the tier table.
    #   core / tools   -> CORE layer: no Vulkan, no GLFW (ADR-011)
    #   presentation   -> wraps vaml-vulkan, so it may see Vulkan
    #   vulkan         -> the only tier allowed to reach Vulkan/GLFW/VMA
    if(lib_name STREQUAL "vulkan")
        set_target_properties(${_target} PROPERTIES VAML_PCH_LAYER "vulkan")
    elseif(lib_name STREQUAL "presentation")
        set_target_properties(${_target} PROPERTIES VAML_PCH_LAYER "presentation")
    elseif(lib_name STREQUAL "tools")
        set_target_properties(${_target} PROPERTIES VAML_PCH_LAYER "tools")
    else()
        set_target_properties(${_target} PROPERTIES VAML_PCH_LAYER "core")
    endif()

    vaml_apply_compiler_policy(${_target})
endfunction()

# Generates the per-library export header into the PUBLIC include tree so it is
# real, committed, searchable, and consumable both in-tree and after install.
function(vaml_artifact_export_header lib_name target export_prefix)
    set(_inc "${CMAKE_CURRENT_SOURCE_DIR}/include/vaml/${lib_name}")
    file(MAKE_DIRECTORY "${_inc}")
    # EXPORT_FILE_NAME is resolved relative to CMAKE_CURRENT_BINARY_DIR, so pass
    # an absolute path to place the generated header alongside the hand-written
    # ones in the public include tree.
    generate_export_header(${target}
        EXPORT_FILE_NAME "${_inc}/export.h"
        EXPORT_MACRO_NAME "${export_prefix}_EXPORT"
    )
    target_include_directories(${target} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    )
endfunction()

# ============================================================================
# vaml_validate_layer_rules()  — configured AFTER all add_subdirectory() calls.
# Walks every CORE-layer library (recorded by vaml_add_library) and fails the
# build if it ever links vaml-vulkan (or Vulkan/GLFW transitively). This makes
# ADR-011 a CMake-enforced invariant, not a convention.
#
# Note: direct linking of vaml-vulkan into vaml-core/vaml-tools is the only
# proxy we can introspect at configure time without parsing third-party link
# interfaces there (GLFW/Vulkan are only ever reachable via vaml-vulkan in this
# project, so forbidding the vaml-vulkan edge fully closes the ADR-011 gap).
# ============================================================================
function(vaml_validate_layer_rules)
    get_property(_core_libs GLOBAL PROPERTY VAML_CORE_LIBRARIES)
    foreach(_core IN LISTS _core_libs)
        get_target_property(_link_txt ${_core} LINK_LIBRARIES)
        if(_link_txt)
            foreach(_dep IN LISTS _link_txt)
                get_target_property(_dep_layer ${_dep} VAML_LAYER)
                if(_dep_layer STREQUAL "VULKAN")
                    message(FATAL_ERROR
                        "ADR-011 VIOLATION: ${_core} links ${_dep} (Vulkan/GLFW). "
                        "src/core and src/tools must NEVER depend on Vulkan/GLFW. "
                        "Remove the dependency in the corresponding CMakeLists.txt.")
                endif()
            endforeach()
        endif()
    endforeach()
endfunction()
