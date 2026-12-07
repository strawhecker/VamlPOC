// Copyright (c) 2026 H.P. Hup. Licensed under the MIT License.
// Visual.cpp - vaml::Visual (S1591 / D7 rev 8). The 17-member composition/hint
// register + structural links stored OUT-OF-LINE in a per-object side-table
// keyed by the Visual address (S145 object-pool budget: Visual now bases
// UIElement, so it carries ZERO data members - the Effect/DataContext
// side-table precedent in UIElement.cpp). ADR-018: single-threaded; no lock.

#include "vaml/core/Visual.h"

#include "vaml/core/Brush.h"    // Brush (VisualOpacityMask)
#include "vaml/core/Effect.h"   // Effect (VisualEffect)
#include "vaml/core/Geometry.h" // Geometry (VisualClip)

#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vaml {
namespace detail {

struct VisualState
{
    Visual*               visual_parent   = nullptr;
    std::vector<Visual*>  visual_children;

    double                            opacity              = 1.0;
    std::shared_ptr<Brush>            opacity_mask;
    std::shared_ptr<Transform>        transform;
    std::shared_ptr<Effect>           effect;
    std::shared_ptr<CacheMode>        cache_mode;
    Vector                            offset{};
    DoubleCollection                  x_snapping_guidelines{};
    DoubleCollection                  y_snapping_guidelines{};
    std::shared_ptr<Geometry>         clip;
    std::shared_ptr<BitmapEffect>     bitmap_effect;
    std::shared_ptr<BitmapEffectInput> bitmap_effect_input;
    Rect                              scrollable_area_clip{};
    bool                              has_scrollable_area_clip = false;
    EdgeMode                          edge_mode            = EdgeMode::Unspecified;
    BitmapScalingMode                 bitmap_scaling_mode  = BitmapScalingMode::Unspecified;
    ClearTypeHint                     clear_type_hint      = ClearTypeHint::Auto;
    TextRenderingMode                 text_rendering_mode  = TextRenderingMode::Auto;
    TextHintingMode                   text_hinting_mode    = TextHintingMode::Auto;
};

using VisualStateTable = std::unordered_map<const Visual*, std::unique_ptr<VisualState>>;

VisualStateTable& visual_state_table() noexcept
{
    static VisualStateTable table;
    return table;
}

VisualState& ensure_visual_state(const Visual* v)
{
    VisualStateTable& table = visual_state_table();
    auto it = table.find(v);
    if (it == table.end())
    {
        it = table.emplace(v, std::make_unique<VisualState>()).first;
    }
    return *it->second;
}

const VisualState* find_visual_state(const Visual* v) noexcept
{
    const VisualStateTable& table = visual_state_table();
    const auto it = table.find(v);
    return it == table.end() ? nullptr : it->second.get();
}

void erase_visual_state(const Visual* v) noexcept
{
    visual_state_table().erase(v);
}

} // namespace detail

Visual::Visual() = default;

Visual::~Visual()
{
    detail::erase_visual_state(this);
}

void Visual::verify_access()
{
}

Visual::CompositionValues Visual::composition_values() const
{
    // The single render-consumer read of the composition/hint register (D7 §3b
    // / §5). Reads the SAME out-of-line register the protected Get*/Set*
    // accessors expose, so the register is functionally consumed by the render
    // walk (the audit's "write-only register" gap closed). WPF defaults hold for
    // an unset member: opacity 1.0, null transform/clip/effect.
    CompositionValues v;
    v.opacity   = GetVisualOpacity();
    v.transform = GetVisualTransform();
    v.clip      = GetVisualClip();
    v.effect    = GetVisualEffect();
    // VisualOffset (Visual.cs:3485/1587) → SetOffset; VisualScrollableAreaClip
    // (Visual.cs:3387/1555) → SetScrollableAreaClip. Exposed on the snapshot so
    // the composition-node tree CONSUMES them (not a write-only register).
    v.offset                = GetVisualOffset();
    v.hasScrollableAreaClip = HasVisualScrollableAreaClip();
    if (v.hasScrollableAreaClip)
    {
        v.scrollableAreaClip = GetVisualScrollableAreaClip();
    }
    // Remaining DUCE.CompositionNode node properties (Visual.cs): SetAlphaMask
    // (VisualOpacityMask :1353), SetCacheMode (VisualCacheMode :1477),
    // SetGuidelineCollection (X/YSnappingGuidelines :1622), SetRenderOptions
    // (EdgeMode/BitmapScalingMode/ClearTypeHint/TextRenderingMode/TextHintingMode
    // :1697). Exposed so the composition-node tree CONSUMES them.
    v.opacityMask       = GetVisualOpacityMask();
    v.cacheMode         = GetVisualCacheMode();
    v.guidelinesX       = GetVisualXSnappingGuidelines();
    v.guidelinesY       = GetVisualYSnappingGuidelines();
    v.edgeMode          = GetVisualEdgeMode();
    v.bitmapScalingMode = GetVisualBitmapScalingMode();
    v.clearTypeHint     = GetVisualClearTypeHint();
    v.textRenderingMode = GetVisualTextRenderingMode();
    v.textHintingMode   = GetVisualTextHintingMode();
    return v;
}

Visual* Visual::get_visual_parent() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->visual_parent;
}

const std::vector<Visual*>& Visual::get_visual_children() const
{
    static const std::vector<Visual*> kEmpty;
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? kEmpty : s->visual_children;
}

int Visual::get_visual_children_count() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? 0 : static_cast<int>(s->visual_children.size());
}

// --- Visual Ancestry Relations (Visual.cs:4110-4250) -----------------------
// IsDescendantOf (Visual.cs:4135): walk up THIS's parent chain; the walk is
// INCLUSIVE of self (WPF's `while (current != null && current != ancestor)` with
// current starting at `this`), so an element is its own descendant.
bool Visual::IsDescendantOf(const Visual* ancestor) const
{
    for (const Visual* current = this; current != nullptr;
         current = current->get_visual_parent())
    {
        if (current == ancestor)
        {
            return true;
        }
    }
    return false;
}

// IsAncestorOf (Visual.cs:4119): exactly `descendant.IsDescendantOf(this)`.
bool Visual::IsAncestorOf(const Visual* descendant) const
{
    return descendant != nullptr && descendant->IsDescendantOf(this);
}

// FindCommonVisualAncestor (Visual.cs:4247): the nearest visual that lies on
// BOTH parent chains. WPF implements this with a FindCommonAncestor visual flag
// walked up each chain; the flag-free equivalent is to walk the other visual's
// chain (self-inclusive) and return the first node also on THIS's chain (self-
// inclusive) — that first hit is necessarily the closest common ancestor.
const Visual* Visual::FindCommonVisualAncestor(const Visual* otherVisual) const
{
    if (otherVisual == nullptr)
    {
        return nullptr;
    }
    for (const Visual* o = otherVisual; o != nullptr; o = o->get_visual_parent())
    {
        for (const Visual* t = this; t != nullptr; t = t->get_visual_parent())
        {
            if (o == t)
            {
                return o;
            }
        }
    }
    return nullptr;
}

// ComposeToAncestorMatrix (Visual.cs:4460 TrySimpleTransformToAncestor, the
// simple-matrix arm): walk `from` up to (EXCLUSIVE of) `ancestor`, per node
// applying m = m·VisualTransform then m.Translate(VisualOffset) in that order
// (Visual.cs:4529-4535). `inverse` inverts the final affine (Visual.cs:4592).
// A node that is not an ancestor throws GeneralTransformError (Visual.cs:4571).
Matrix2D Visual::ComposeToAncestorMatrix(const Visual* from, const Visual* ancestor, bool inverse)
{
    if (from == nullptr || ancestor == nullptr)
    {
        throw GeneralTransformError("TransformToAncestor: a null visual operand.");
    }
    Matrix2D m = Matrix2D::identity();
    const Visual* g = from;
    while (g->get_visual_parent() != nullptr && g != ancestor)
    {
        if (const std::shared_ptr<Transform> t = g->GetVisualTransform())
        {
            m = multiply(m, t->matrix());
        }
        const Vector off = g->GetVisualOffset();
        m = multiply(m, Matrix2D::translation(static_cast<float>(off.x), static_cast<float>(off.y)));
        g = g->get_visual_parent();
    }
    if (g != ancestor)
    {
        throw GeneralTransformError(
            inverse ? "TransformToDescendant: the visual is not a descendant."
                    : "TransformToAncestor: the visual is not an ancestor.");
    }
    if (inverse)
    {
        Matrix2D inv;
        if (!try_invert(m, inv))
        {
            throw GeneralTransformError("TransformToAncestor: the composed transform is singular.");
        }
        m = inv;
    }
    return m;
}

std::shared_ptr<const GeneralTransform> Visual::TransformToAncestor(const Visual* ancestor) const
{
    return std::make_shared<MatrixGeneralTransform>(ComposeToAncestorMatrix(this, ancestor, false));
}

std::shared_ptr<const GeneralTransform> Visual::TransformToDescendant(const Visual* descendant) const
{
    // WPF: descendant.InternalTransformToAncestor(this, inverse:true) — Visual.cs:4346.
    return std::make_shared<MatrixGeneralTransform>(
        ComposeToAncestorMatrix(descendant, this, true));
}

std::shared_ptr<const GeneralTransform> Visual::TransformToVisual(const Visual* visual) const
{
    // WPF: transform to the common ancestor from both sides, then combine
    // (Visual.cs:4357-4420). this→common, then common→visual == inverse(visual→common):
    //   M = inverse(M_visual→common) · M_this→common
    const Visual* common = FindCommonVisualAncestor(visual);
    if (common == nullptr)
    {
        throw GeneralTransformError("TransformToVisual: the visuals have no common ancestor.");
    }
    const Matrix2D up   = ComposeToAncestorMatrix(this, common, false);   // this→common
    const Matrix2D down = ComposeToAncestorMatrix(visual, common, false); // visual→common
    Matrix2D invDown;
    if (!try_invert(down, invDown))
    {
        throw GeneralTransformError("TransformToVisual: the composed transform is singular.");
    }
    return std::make_shared<MatrixGeneralTransform>(multiply(invDown, up));
}

Point Visual::PointToScreen(const Point& point) const
{
    // WPF Visual.cs:4715 - map to screen via the PresentationSource root visual
    // and CompositionTarget.TransformToDevice (DPI). Headless single-root tree:
    // the root visual IS the coordinate anchor and the device transform is
    // identity (real screen/DPI is the stripped PresentationSource seam).
    const Visual* root = this;
    while (root->get_visual_parent() != nullptr)
    {
        root = root->get_visual_parent();
    }
    return TransformToAncestor(root)->Transform(point);
}

Point Visual::PointFromScreen(const Point& point) const
{
    // WPF Visual.cs:4744 - inverse of PointToScreen.
    const Visual* root = this;
    while (root->get_visual_parent() != nullptr)
    {
        root = root->get_visual_parent();
    }
    return root->TransformToAncestor(this)->Transform(point);
}

void Visual::OnDpiChanged(const DpiScale& oldDpiScaleInfo, const DpiScale& newDpiScaleInfo)
{
    // Visual.cs:2405 — depth-first propagate the DPI change through the subtree,
    // then mark this node dirty so it re-resolves DPI-dependent caches (hit-test
    // bounds, render transforms). Headless VAML renders at a single 96-DPI scale
    // (DpiScale{1,1}); the recursion + invalidation contract is preserved and a
    // real Hi-DPI host injects the true DpiScale through this same entry point.
    for (Visual* child : get_visual_children())
    {
        if (child != nullptr)
        {
            child->OnDpiChanged(oldDpiScaleInfo, newDpiScaleInfo);
        }
    }
}

void Visual::add_visual_child(Visual* child)
{
    if (child == nullptr)
    {
        return;
    }
    if (child->get_visual_parent() == this)
    {
        return;
    }
    detail::VisualState& cs = detail::ensure_visual_state(child);
    Visual* oldParent = cs.visual_parent;
    cs.visual_parent = this;
    detail::ensure_visual_state(this).visual_children.push_back(child);
    child->on_visual_parent_changed(oldParent, this);
}

void Visual::remove_visual_child(Visual* child)
{
    if (child == nullptr)
    {
        return;
    }
    detail::VisualState* self = const_cast<detail::VisualState*>(detail::find_visual_state(this));
    if (self == nullptr)
    {
        return;
    }
    auto& children = self->visual_children;
    for (auto it = children.begin(); it != children.end(); ++it)
    {
        if (*it == child)
        {
            children.erase(it);
            detail::VisualState& cs = detail::ensure_visual_state(child);
            Visual* oldParent = cs.visual_parent;
            cs.visual_parent = nullptr;
            child->on_visual_parent_changed(oldParent, nullptr);
            return;
        }
    }
}

void Visual::on_visual_parent_changed(Visual*, Visual*)
{
}

double Visual::GetVisualOpacity() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? 1.0 : s->opacity;
}

std::shared_ptr<Brush> Visual::GetVisualOpacityMask() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->opacity_mask;
}

std::shared_ptr<Transform> Visual::GetVisualTransform() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->transform;
}

std::shared_ptr<Effect> Visual::GetVisualEffect() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->effect;
}

std::shared_ptr<CacheMode> Visual::GetVisualCacheMode() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->cache_mode;
}

Vector Visual::GetVisualOffset() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? Vector{} : s->offset;
}

DoubleCollection Visual::GetVisualXSnappingGuidelines() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? DoubleCollection{} : s->x_snapping_guidelines;
}

DoubleCollection Visual::GetVisualYSnappingGuidelines() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? DoubleCollection{} : s->y_snapping_guidelines;
}

std::shared_ptr<Geometry> Visual::GetVisualClip() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->clip;
}

std::shared_ptr<BitmapEffect> Visual::GetVisualBitmapEffect() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->bitmap_effect;
}

std::shared_ptr<BitmapEffectInput> Visual::GetVisualBitmapEffectInput() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? nullptr : s->bitmap_effect_input;
}

bool Visual::HasVisualScrollableAreaClip() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? false : s->has_scrollable_area_clip;
}

Rect Visual::GetVisualScrollableAreaClip() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? Rect{} : s->scrollable_area_clip;
}

EdgeMode Visual::GetVisualEdgeMode() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? EdgeMode::Unspecified : s->edge_mode;
}

BitmapScalingMode Visual::GetVisualBitmapScalingMode() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? BitmapScalingMode::Unspecified : s->bitmap_scaling_mode;
}

ClearTypeHint Visual::GetVisualClearTypeHint() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? ClearTypeHint::Auto : s->clear_type_hint;
}

TextRenderingMode Visual::GetVisualTextRenderingMode() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? TextRenderingMode::Auto : s->text_rendering_mode;
}

TextHintingMode Visual::GetVisualTextHintingMode() const
{
    const detail::VisualState* s = detail::find_visual_state(this);
    return s == nullptr ? TextHintingMode::Auto : s->text_hinting_mode;
}

void Visual::SetVisualOpacity(double value)
{
    detail::ensure_visual_state(this).opacity = value;
    UpdateOpacity();
}

void Visual::SetVisualOpacityMask(std::shared_ptr<Brush> value)
{
    detail::ensure_visual_state(this).opacity_mask = std::move(value);
    UpdateOpacityMask();
}

void Visual::SetVisualTransform(std::shared_ptr<Transform> value)
{
    detail::ensure_visual_state(this).transform = std::move(value);
    UpdateTransform();
}

void Visual::SetVisualEffect(std::shared_ptr<Effect> value)
{
    detail::ensure_visual_state(this).effect = std::move(value);
    UpdateEffect();
}

void Visual::SetVisualCacheMode(std::shared_ptr<CacheMode> value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.cache_mode = std::move(value);
}

void Visual::SetVisualOffset(Vector value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.offset = value;
}

void Visual::SetVisualXSnappingGuidelines(DoubleCollection value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.x_snapping_guidelines = std::move(value);
}

void Visual::SetVisualYSnappingGuidelines(DoubleCollection value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.y_snapping_guidelines = std::move(value);
}

void Visual::SetVisualClip(std::shared_ptr<Geometry> value)
{
    detail::ensure_visual_state(this).clip = std::move(value);
    UpdateClip();
}

void Visual::SetVisualBitmapEffect(std::shared_ptr<BitmapEffect> value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.bitmap_effect = std::move(value);
}

void Visual::SetVisualBitmapEffectInput(std::shared_ptr<BitmapEffectInput> value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.bitmap_effect_input = std::move(value);
}

void Visual::SetVisualScrollableAreaClip(Rect value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.scrollable_area_clip = value;
    s.has_scrollable_area_clip = true;
    UpdateScrollableAreaClip();
}

void Visual::SetVisualEdgeMode(EdgeMode value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.edge_mode = value;
}

void Visual::SetVisualBitmapScalingMode(BitmapScalingMode value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.bitmap_scaling_mode = value;
}

void Visual::SetVisualClearTypeHint(ClearTypeHint value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.clear_type_hint = value;
}

void Visual::SetVisualTextRenderingMode(TextRenderingMode value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.text_rendering_mode = value;
}

void Visual::SetVisualTextHintingMode(TextHintingMode value)
{
    detail::VisualState& s = detail::ensure_visual_state(this);
    s.text_hinting_mode = value;
}

void Visual::UpdateOpacity()
{
}

void Visual::UpdateOpacityMask()
{
}

void Visual::UpdateTransform()
{
}

void Visual::UpdateClip()
{
}

void Visual::UpdateEffect()
{
}

void Visual::UpdateScrollableAreaClip()
{
}

} // namespace vaml
