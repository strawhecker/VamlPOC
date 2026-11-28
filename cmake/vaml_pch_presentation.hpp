// vaml_pch_presentation.hpp — shared precompiled-header root, PRESENTATION TIER.
//
// core tier + every public presentation-layer header (11). Consumers:
// vaml-presentation and vaml-presentation-tests.
//
// Include-path justification: vaml-presentation PUBLIC-links vaml-vulkan, which
// PUBLIC-links vaml-core, so both the core and the vulkan include roots are on
// this target's path. We deliberately do NOT pull the vulkan tier in here: the
// presentation public headers that need Vulkan types include them themselves,
// and adding 40 vulkan headers would only widen the invalidation unit.
//
// ADR-011: vaml-presentation is a VULKAN-layer target (it wraps the primitives)
// but it never joins the CORE aggregation — core/tools stay Vulkan-free.
#ifndef VAML_PCH_PRESENTATION_HPP
#define VAML_PCH_PRESENTATION_HPP

#include "vaml_pch_core.hpp"

// --- presentation export surface -------------------------------------------
#include <vaml/presentation/export.h>
#include <vaml/presentation/version.h>

// --- presentation framework -------------------------------------------------
#include <vaml/presentation/VamlRenderer.h>   // 47 TUs
#include <vaml/presentation/Presenter.h>
#include <vaml/presentation/RenderTarget.h>
#include <vaml/presentation/dpi.h>

// --- scan / compliance tooling ---------------------------------------------
#include <vaml/presentation/scan/Scanner.h>
#include <vaml/presentation/scan/ScanDeclaration.h>
#include <vaml/presentation/scan/PixelDiff.h>
#include <vaml/presentation/scan/CapabilityCatalogue.h>
#include <vaml/presentation/scan/EmitterMetadata.h>

#endif // VAML_PCH_PRESENTATION_HPP
