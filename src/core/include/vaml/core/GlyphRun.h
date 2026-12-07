#pragma once
// S1591 closure: the former GlyphRun MINIMAL REAL marker is retired (resolved
// in place, banner preserved in progress.md). The data contract below is the
// real WPF GlyphRun surface; the outline/ink queries delegate to the
// host-injected GlyphTypeface backend seam.
//
// VAML GlyphRun — WPF GlyphRun (GlyphRun.cs) 1:1 data contract.
//
// A run of already-shaped glyphs. WPF's GlyphRun carries the glyph stream plus
// a GlyphTypeface; the outline/metric/ink machinery lives in GlyphTypeface and
// the text stack (DWrite). Here the observable DATA fields are translated
// faithfully (the part DrawingContext::draw_glyph_run and the glyph cache
// consume); the geometry/ink queries delegate to the host-injected GlyphTypeface
// backend seam — the same "strip the mechanism, preserve the contract" posture
// used for the scheduler seam.

#include "vaml/core/Geometry.h"   // Point, Rect (layout value types)

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace vaml {

class Geometry;        // abstract drawing geometry (graphics subsystem)
class GlyphTypeface;   // font backend seam (GlyphTypeface.cs)
class XmlLanguage;     // XmlLanguage.cs

// WPF CharacterHit (GlyphRun+CharacterHit.cs) — a caret position in a run.
struct CharacterHit
{
    int first_character_index = 0;
    int trailing_length       = 0;
};

class VAML_CORE_EXPORT GlyphRun
{
public:
    GlyphRun() = default;

    // ---- GlyphRun.cs property surface (data contract) ----

    // GlyphRun.cs:797 (float; the DPI scale the run is shaped for).
    [[nodiscard]] float pixels_per_dip() const { return pixels_per_dip_; }
    void set_pixels_per_dip(float value) { pixels_per_dip_ = value; }

    // GlyphRun.cs:857
    [[nodiscard]] Point baseline_origin() const { return baseline_origin_; }
    void set_baseline_origin(Point value) { baseline_origin_ = value; }

    // GlyphRun.cs:874
    [[nodiscard]] double font_rendering_em_size() const { return font_rendering_em_size_; }
    void set_font_rendering_em_size(double value) { font_rendering_em_size_ = value; }

    // GlyphRun.cs:891
    [[nodiscard]] GlyphTypeface* glyph_typeface() const { return glyph_typeface_; }
    void set_glyph_typeface(GlyphTypeface* value) { glyph_typeface_ = value; }

    // GlyphRun.cs:913
    [[nodiscard]] int bidi_level() const { return bidi_level_; }
    void set_bidi_level(int value) { bidi_level_ = value; }

    // GlyphRun.cs:944
    [[nodiscard]] bool is_sideways() const { return is_sideways_; }
    void set_is_sideways(bool value) { is_sideways_ = value; }

    // GlyphRun.cs:970 (IList<bool>)
    [[nodiscard]] const std::vector<bool>& caret_stops() const { return caret_stops_; }
    void set_caret_stops(std::vector<bool> value) { caret_stops_ = std::move(value); }

    // GlyphRun.cs:1025 (IList<ushort>)
    [[nodiscard]] const std::vector<std::uint16_t>& cluster_map() const { return cluster_map_; }
    void set_cluster_map(std::vector<std::uint16_t> value) { cluster_map_ = std::move(value); }

    // GlyphRun.cs:1047 (IList<char>)
    [[nodiscard]] const std::vector<char>& characters() const { return characters_; }
    void set_characters(std::vector<char> value) { characters_ = std::move(value); }

    // GlyphRun.cs:1068 (IList<ushort>)
    [[nodiscard]] const std::vector<std::uint16_t>& glyph_indices() const { return glyph_indices_; }
    void set_glyph_indices(std::vector<std::uint16_t> value) { glyph_indices_ = std::move(value); }

    // GlyphRun.cs:1098 (IList<double>)
    [[nodiscard]] const std::vector<double>& advance_widths() const { return advance_widths_; }
    void set_advance_widths(std::vector<double> value) { advance_widths_ = std::move(value); }

    // GlyphRun.cs:1127 (IList<Point>)
    [[nodiscard]] const std::vector<Point>& glyph_offsets() const { return glyph_offsets_; }
    void set_glyph_offsets(std::vector<Point> value) { glyph_offsets_ = std::move(value); }

    // GlyphRun.cs:1146
    [[nodiscard]] XmlLanguage* language() const { return language_; }
    void set_language(XmlLanguage* value) { language_ = value; }

    // GlyphRun.cs:1168
    [[nodiscard]] const std::string& device_font_name() const { return device_font_name_; }
    void set_device_font_name(std::string value) { device_font_name_ = std::move(value); }

    // ---- GlyphRun.cs queries — outline/ink supplied by the GlyphTypeface seam ----

    // GlyphRun.cs:1546 — glyph outline geometry for this run.
    [[nodiscard]] Geometry* build_geometry() const;
    // GlyphRun.cs:1223 — tight ink box (needs glyph black-boxes from GlyphTypeface).
    [[nodiscard]] Rect compute_ink_bounding_box() const;
    // GlyphRun.cs — alignment-box (em box scaled by FontRenderingEmSize).
    [[nodiscard]] Rect compute_alignment_box() const;

private:
    float                                            pixels_per_dip_       = 1.0f;
    Point                                            baseline_origin_{};
    double                                           font_rendering_em_size_ = 0.0;
    GlyphTypeface*                                   glyph_typeface_       = nullptr;
    int                                              bidi_level_           = 0;
    bool                                             is_sideways_          = false;
    std::vector<bool>                                caret_stops_;
    std::vector<std::uint16_t>                       cluster_map_;
    std::vector<char>                                characters_;
    std::vector<std::uint16_t>                       glyph_indices_;
    std::vector<double>                              advance_widths_;
    std::vector<Point>                               glyph_offsets_;
    XmlLanguage*                                     language_             = nullptr;
    std::string                                      device_font_name_;
};

} // namespace vaml
