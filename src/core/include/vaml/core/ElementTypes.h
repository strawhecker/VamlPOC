#pragma once
// S1500 — shared enum + forward-declaration header for the Element
// family. Extracted verbatim from Element.h (S1500 segmentation). Include
// this before any per-class Element header.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace vaml {


// Forward declaration of the S500 per-item template (defined in DataTemplate.h,
// which Element.h must NOT include — ListBox only needs the non-owning observer
// pointer to the authored DataTemplate; the full type is used in Element.cpp +
// the reader + the DataTemplate TU).
class DataTemplate;


// Forward declaration of the S500 minimal per-item host (defined in
// ContentPresenter.h, included by Element.cpp where the per-item rendering
// builds it; ListBox declares the type only via the render_items body, so this
// forward declaration is enough for the header).
class ContentPresenter;


// Forward declaration of the S325 KeyCode scoped enum (defined in FocusManager.h
// which Element.h cannot include — the dependency cycle direction is Element ->
// UIElement -> FocusManager). A fixed underlying type (uint8_t) makes the scoped
// enum forward-declarable; the TextBox (S402) is the S10 control that consumes
// it on its editing entry point. FocusManager.h remains the single definition.
enum class KeyCode : std::uint8_t;


// StackPanel — REAL panel control (S129). RESOLVES the S087 MINIMAL REAL
// seed at its own sprint (NO-GAP, not a backfill). Re-based onto UIElement so
// it participates in the visual tree + Measure/Arrange layout.
//
// Orientation rides the Int32 value path (same convention as Visibility /
// alighment enums). The stack algorithm + last-child-stretch live in
// Element.cpp's MeasureOverride/ArrangeOverride (see the S129 header notes).
//
// NO-GAP hand-off (recorded, not silent): S130 (dep:S129) is the dedicated
// exhaustive DesiredSize + stretch-correctness test suite; S131 (Grid) adopts
// this panel Measure/Arrange pattern.
// S11p (WPF-fidelity re-pointing): ORDINALS NOW MATCH WPF (Orientation.cs:
// `Orientation { Horizontal=0, Vertical=1 }`). Previously vaml had it REVERSED
// (Vertical=0, Horizontal=1). All consumers compare by NAME
// (`orientation() == Orientation::Horizontal`), so re-pointing only changes the
// numeric slots; the StackPanel/WrapPanel Orientation DP default is expressed
// SYMBOLICALLY (Orientation::Vertical), never a bare 0.
enum class Orientation : std::uint8_t
{
    Horizontal = 0, // children stack left-to-right
    Vertical   = 1, // children stack top-to-bottom (default)
};


// The Dock edge enum (S470). Carried as Int32 via the DockPanel.Dock DP path.
// WPF-faithful: `Dock` is exactly { Left=0, Top=1, Right=2, Bottom=3 } (WPF
// Dock.cs) — there is NO `Fill` member. The "last child fills the remaining
// interior" behavior comes from the separate `DockPanel.LastChildFill` bool
// (default true; registered in ElementDpFidelity.cpp), NOT from a Dock value —
// the S470 algorithm keys the fill on position (`isLast`), never on a value.
enum class Dock : std::uint8_t
{
    Left   = 0,
    Top    = 1,
    Right  = 2,
    Bottom = 3,
};


// S400_1 (dep:S400) — the REAL Icon control (per ADR-015). Re-based onto
// UIElement so it participates in the visual tree + Measure/Arrange. The icon
// asset itself (an Object resource — the icon asset reference produced through
// the S360_1 ResourceDictionary + an owned asset object) is RESOLVED from the
// DPs; the SDF/atlas quad that renders it is the vulkan side (S400_1 render).
// This control owns the DECISION surface (the DPs + the resolution contract);
// the render emits the quad via the cached-icon provider + best-fit (recorded
// NO-GAP — see below). WPF's IconBase/ContentControl keep the layout box; here
// Width/Height/Stretch drive the final box via the S122 alignment + S123
// measure contract.
//
// DP SURFACE (the S400_1 title, recorded in the plan):
//   - IconKey   (String, default "") — the strong resource key THE S360_1 walk
//                resolves (fetch via resolve_icon). NEVER a path/URI/script
//                (ADR-015 structural rule).
//   - Source    (String, default "") — an optional DIRECT BYTE-asset reference
//                (a packaged icon asset the app registered under this key path;
//                mirrors Source as the raw asset slot). When both are set,
//                IconKey wins (the resource dictionary is the ADR-015 authority).
//   - TintMode  (Int32, default Preserve=0) — {Preserve | Monochrome}: map to
//                the S205_1 Monochrome UI shader kind (Mask) vs the multicolor
//                (Preserve) sample. See TintMode enum below.
//   - Foreground (BrushId, default 0) — resolves through the S364 brush
//                registry (WPF-faithful brush read, mirrors Text). Used as the
//                Monochrome tint color.
//   - Width / Height (Double, default 0 = auto) — the icon's LOGICAL box on the
//                axis; 0 = auto (the authored asset's natural size).
//   - Stretch   (Int32, default None=0) — how the rendered asset fits its box:
//                { None, Fill, Uniform, UniformToFill } (the S213_1 best-fit +
//                the box layout). Carried as Int32 (the S207 Int32-value-path
//                convention). Scope note: the IMAGE aspect-fit math that maps
//                Stretch -> the quad's physical box + the S213_1 best-fit
//                CROSS-REFERENCE is the render step; this control carries the DP.
//
// TintMode enum (the title's {Preserve | Monochrome} — the S400_1 identity,
// recorded NO-GAP in S205_1: TintMode=Preserve samples the multicolor texture
// via the existing quad/SDF-text kinds; TintMode=Monochrome consumes
// UiShaderKind::Monochrome).
enum class IconTintMode : std::uint8_t
{
    Preserve  = 0, // sample the asset's FULL COLOR (multicolor texture)
    Monochrome = 1, // single-channel alpha-mask, tinted by Foreground in-shader
};


// WPF `Stretch` (Media\Generated\Stretch.cs) — the REAL media enum name and
// exact ordinals { None=0, Fill=1, Uniform=2, UniformToFill=3 }. It is the
// property type of Shape.Stretch (Shape.cs:41-56), Image.Stretch/Direction,
// Viewbox.Stretch and the S400_1 asset fit. The prior VAML-only name
// `IconStretch` was an invented re-spelling of a REAL WPF type: the WPF name is
// restored here and `IconStretch` is retained ONLY as an alias so the existing
// Int32 DP call sites keep compiling (no second enum, no ordinal drift).
enum class Stretch : std::uint8_t
{
    None          = 0, // natural size (no scale) — the S213_1 "none" policy parity
    Fill          = 1, // stretch to the box (both axes)
    Uniform       = 2, // scale to fit, preserving aspect (letterbox)
    UniformToFill = 3, // scale to cover, preserving aspect (crop)
};
// Historical VAML spelling of the WPF `Stretch` type — an ALIAS, never a second
// enum (one ordinal set, one identity).
using IconStretch = Stretch;

// WPF `PenLineCap` (Media\Generated\PenLineCap.cs) — the ends of a stroked line,
// carried as Int32 (the S207 Int32-value-path convention) by
// Shape.StrokeStartLineCap / StrokeEndLineCap / StrokeDashCap (Shape.cs:186-254).
enum class PenLineCap : std::uint8_t
{
    Flat     = 0,
    Square   = 1,
    Round    = 2,
    Triangle = 3,
};

// WPF `PenLineJoin` (Media\Generated\PenLineJoin.cs) — the corners of a stroked
// line, carried as Int32 by Shape.StrokeLineJoin (Shape.cs:257-278).
enum class PenLineJoin : std::uint8_t
{
    Miter = 0,
    Bevel = 1,
    Round = 2,
};

} // namespace vaml
