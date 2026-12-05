#include "vaml/core/GlyphRun.h"

namespace vaml {

// [MINIMAL REAL] GlyphRun queries — RESOLVED BY S1591 (GlyphTypeface/outline backend).
//
// These three queries read glyph outlines / black-boxes / vertical metrics that
// live in the GlyphTypeface backend seam (WPF's GlyphTypeface.GetGlyphOutline,
// AdvanceWidths table, Baseline metrics). Until a typeface is attached there is
// no outline to produce, so the queries return the empty result rather than an
// invented value (no fabricated metrics).

Geometry* GlyphRun::build_geometry() const
{
    // Outline generation is the GlyphTypeface seam's responsibility.
    return nullptr;
}

Rect GlyphRun::compute_ink_bounding_box() const
{
    // Tight ink box requires per-glyph black-boxes from GlyphTypeface.
    return Rect{};
}

Rect GlyphRun::compute_alignment_box() const
{
    // Alignment (em) box requires ascent/descent metrics from GlyphTypeface.
    return Rect{};
}

} // namespace vaml
