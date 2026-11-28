// vaml_pch_tools.hpp — shared precompiled-header root, TOOLS TIER.
//
// core tier + every public tools-layer header (9). Consumers: vaml-tools itself
// and vaml-tools-tests.
//
// Include-path justification: vaml-tools is created by vaml_add_library("tools"),
// which publishes src/tools/include PUBLIC, and it PRIVATE-links vaml-core — a
// PRIVATE link still delivers vaml-core's INTERFACE include directories to
// vaml-tools' OWN compilation, so the core tier is resolvable here. (It is NOT
// resolvable from vamlcc, which links vaml-tools: vaml-core's includes do not
// propagate through that PRIVATE edge. vamlcc therefore stays on the std tier —
// see vaml/tools/Vamlc.h, which needs only export.h + six STL headers.)
//
// ADR-011: vaml-tools is a CORE-layer target and must never see Vulkan/GLFW.
// Nothing in this tier may include a vaml/vulkan/* header.
#ifndef VAML_PCH_TOOLS_HPP
#define VAML_PCH_TOOLS_HPP

#include "vaml_pch_core.hpp"

// --- tools export surface ---------------------------------------------------
#include <vaml/tools/export.h>
#include <vaml/tools/version.h>

// --- compiler surface -------------------------------------------------------
#include <vaml/tools/Vamlc.h>                   // 21 TUs
#include <vaml/tools/VBamlReader.h>             // 14 TUs
#include <vaml/tools/vbaml/VbamlSchema.h>
#include <vaml/tools/vbaml/VbamlSerializer.h>
#include <vaml/tools/BindingValidator.h>
#include <vaml/tools/Pack.h>
#include <vaml/tools/parity/DualPathParity.h>

#endif // VAML_PCH_TOOLS_HPP
