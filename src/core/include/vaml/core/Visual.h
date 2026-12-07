// Copyright (c) 2026 H.P. Hup. Licensed under the MIT License.
// Visual.h — vaml::Visual. Real per the NO MINIMAL REAL rule (S1591 / D7 rev 8).
//
// Faithful 1:1 with WPF's System.Windows.Media.Visual
// (PresentationCore/System/Windows/Media/Visual.cs). This is the render-tree
// base. D7 delivers the COMPOSITION/HINT REGISTER (the 17 members the node-
// composition stage consumes); the REMAINDER of Visual's API surface (structural/
// tree, transform, hit-test, drawing-access, events) is delivered by Visual's
// own translation step (forward-binding, see the plan §10) — not part of D7.
//
// WPF's DispatcherObject/Dispatcher affinity storage, DependencyObject internal
// plumbing, and the retained-mode DrawingContext recording are the threading/GC
// machinery the translation contract strips: the OBSERVABLE contract preserved
// here is a single-thread affinity ASSERTION + the composition/hint register.
//
// STORAGE (S145 object-pool budget — THE REBASE STEP, S1591): Visual is now the
// base of UIElement (UIElement : Visual : DependencyObject — the WPF hierarchy).
// So that the pooled UIElement slot size stays within ObjectPool::kSlotSize
// (ObjectPool_test.cpp:32, the S145 gate), Visual carries ZERO DATA MEMBERS: the
// 17-member composition/hint register AND the structural parent/child links are
// held OUT-OF-LINE in a per-object side-table keyed by the Visual's address (the
// Effect/DataContext/ResourceDictionary side-table precedent in UIElement.cpp).
// Because Visual declares no data member of its own — and the vtable pointer
// already lives on DependencyObject (single inheritance) — rebasing UIElement
// onto Visual does NOT grow sizeof(UIElement). The getters/setters below are
// defined out-of-line in Visual.cpp against that side-table.
//
// The old IVisualRenderer / Visual::on_render seam is REMOVED (S1591 rev 8 §4):
// the single render authority is DrawingContext + UIElement::OnRender.

#pragma once

#include <memory>
#include <vector>

#include "vaml/core/DependencyObject.h"
#include "vaml/core/DrawingContext.h" // Vector, DoubleCollection, EdgeMode, etc.
#include "vaml/core/Geometry.h"       // Rect, Point, Size
#include "vaml/core/Transform.h"      // Transform (VisualTransform)
#include "vaml/core/GeneralTransform.h" // GeneralTransform (TransformToAncestor return)
#include "vaml/core/LayoutSlot.h"       // DpiScale (already-authored value type) for OnDpiChanged
#include "vaml/core/export.h"

namespace vaml {

class Brush;         // Media/Brush.cs            (VisualOpacityMask)
class Effect;        // Media/Effects/Effect.cs   (VisualEffect)
class CacheMode;     // Media/CacheMode.cs        (VisualCacheMode)
class BitmapEffect;  // Media/Effects/BitmapEffect.cs       [Obsolete]
class BitmapEffectInput; // Media/Effects/BitmapEffectInput.cs [Obsolete]

class VAML_CORE_EXPORT Visual : public DependencyObject
{
public:
    Visual();
    ~Visual() override;

    // Affinity assertion seam (DispatcherObject affinity stripped, contract kept).
    void verify_access();

    // --- D7 render-consumer seam (family-or-assembly analogue) --------------
    // The COMPOSITION snapshot the render walk consumes. WPF reaches a Visual's
    // composition values through the MIL composition node (the protected
    // Get*Visual* accessors feed Set*Node, the renderer reads the node). VAML has
    // no MIL node; this public seam is the single read point the vaml-vulkan
    // render walk (UiSceneEncoder::apply_element_render_state) uses — the same
    // "internal read reached across the library boundary" precedent as
    // UIElement::RenderContent (public driver seam). It reads the SAME
    // composition/hint register the protected accessors expose, so the register
    // is FUNCTIONALLY CONSUMED (not write-only): Opacity → group alpha,
    // Transform → the item Model, Clip → the item scissor. A member left unset
    // returns its WPF default (opacity 1.0, null transform/clip/effect).
    struct CompositionValues
    {
        double                     opacity   = 1.0;   // VisualOpacity (default 1.0)
        std::shared_ptr<Transform> transform;         // VisualTransform (null → identity)
        std::shared_ptr<Geometry>  clip;              // VisualClip (null → no geometry clip)
        std::shared_ptr<Effect>    effect;            // VisualEffect (null → none)
        // VisualOffset (Vector, default (0,0)) → CompositionNode.SetOffset
        // (Visual.cs:1587). Consumed by the composition-node tree.
        Vector                     offset{};          // VisualOffset (default (0,0))
        // VisualScrollableAreaClip (Rect?, default null) → CompositionNode.
        // SetScrollableAreaClip (Visual.cs:1555). `scrollableAreaClip` is valid
        // iff `hasScrollableAreaClip` (the WPF `Rect?` HasValue).
        bool                       hasScrollableAreaClip = false;
        Rect                       scrollableAreaClip{};  // valid iff hasScrollableAreaClip

        // --- Remaining DUCE.CompositionNode node properties (Visual.cs) ------
        // The SAME family of register members the composition node carries. Each
        // is exposed here so the composition-node tree CONSUMES it (not a write-
        // only register). WPF ground truth per field below; the reference
        // compositor applies each to the WHOLE flattened sub-tree (GroupComposite).
        // VisualOpacityMask (Brush) → SetAlphaMask (Visual.cs:1353). The mask's
        // coverage modulates the flattened sub-tree alpha. `opacityMask` null →
        // no mask (WPF default).
        std::shared_ptr<Brush>     opacityMask;       // VisualOpacityMask (null → none)
        // VisualCacheMode (CacheMode) → SetCacheMode (Visual.cs:1477). A raster
        // cache hint; no observable pixel change.
        std::shared_ptr<CacheMode> cacheMode;         // VisualCacheMode (null → none)
        // VisualXSnappingGuidelines / VisualYSnappingGuidelines (DoubleCollection)
        // → SetGuidelineCollection (Visual.cs:1622). Device-pixel snapping hints.
        DoubleCollection           guidelinesX;       // VisualXSnappingGuidelines
        DoubleCollection           guidelinesY;       // VisualYSnappingGuidelines
        // VisualEdgeMode / VisualBitmapScalingMode / VisualClearTypeHint /
        // VisualTextRenderingMode / VisualTextHintingMode → SetRenderOptions
        // (Visual.cs:1697). Rendering hint flags (EdgeMode::Aliased disables AA).
        EdgeMode                   edgeMode           = EdgeMode::Unspecified;
        BitmapScalingMode          bitmapScalingMode  = BitmapScalingMode::Unspecified;
        ClearTypeHint              clearTypeHint      = ClearTypeHint::Auto;
        TextRenderingMode          textRenderingMode  = TextRenderingMode::Auto;
        TextHintingMode            textHintingMode    = TextHintingMode::Auto;
    };
    [[nodiscard]] CompositionValues composition_values() const;

    // --- Structural (forward-binding: Visual's own translation step, §10) ----
    // The full WPF structural API (GetVisualChild/VisualChildrenCount/Add/Remove
    // VisualChild/SetVisualParent) is delivered by Visual's own step, not D7;
    // the existing surface is retained here, backed by the side-table.
    [[nodiscard]] Visual* get_visual_parent() const;
    [[nodiscard]] const std::vector<Visual*>& get_visual_children() const;
    void add_visual_child(Visual* child);
    void remove_visual_child(Visual* child);
    [[nodiscard]] int get_visual_children_count() const;

    // --- Visual Ancestry Relations (Visual.cs:4110-4250) --------------------
    // Faithful public contract. WPF takes/returns DependencyObject and also
    // traverses Visual3D; VAML's render tree is 2D Visual-only, so the argument/
    // result is the Visual render node (the 2D path WPF itself takes when the
    // operand is a Visual). Semantics verified against source:
    //   IsAncestorOf(descendant)   == descendant->IsDescendantOf(this)  (:4119)
    //   IsDescendantOf(ancestor)   == ancestor occurs on the this->parent chain
    //                                 INCLUSIVE of self (:4135-4167)
    //   FindCommonVisualAncestor   == nearest visual shared by both parent
    //                                 chains, or null (:4247).
    [[nodiscard]] bool IsAncestorOf(const Visual* descendant) const;
    [[nodiscard]] bool IsDescendantOf(const Visual* ancestor) const;
    [[nodiscard]] const Visual* FindCommonVisualAncestor(const Visual* otherVisual) const;

    // --- Coordinate transforms (Visual.cs:4300 / 4340 / 4357) --------------
    // Faithful composition of the descendent→ancestor affine
    // (Visual.cs:4460 TrySimpleTransformToAncestor): walking `this` up to
    // (EXCLUSIVE of) `ancestor`, per node m = m·VisualTransform then
    // m.Translate(VisualOffset). A node that is not an ancestor throws
    // GeneralTransformError (WPF Visual_NotAnAncestor, Visual.cs:4573).
    //
    // STRIP: the WPF arms for BitmapEffect/Visual3D(Effect) transitions
    // (Visual.cs:4493-4568) build a GeneralTransformGroup; effects are stripped
    // in the VAML render path, so the simple matrix arm is the whole contract
    // here. `TransformToAncestor(Visual3D)` (Visual.cs:4321) is 3D — out of this
    // 2D Visual translation (no Visual3D parent in a 2D render tree).
    [[nodiscard]] std::shared_ptr<const GeneralTransform> TransformToAncestor(const Visual* ancestor) const;
    [[nodiscard]] std::shared_ptr<const GeneralTransform> TransformToDescendant(const Visual* descendant) const;
    [[nodiscard]] std::shared_ptr<const GeneralTransform> TransformToVisual(const Visual* visual) const;

    // WPF Visual.cs:4715 / :4744 - PointToScreen / PointFromScreen. In WPF these
    // map through the PresentationSource root visual and
    // CompositionTarget.TransformToDevice (DPI). VAML is a headless single-root
    // visual tree (no HwndSource), so the honest contract is root-visual space
    // with an identity device transform; the real screen/DPI mapping is exercised
    // through the (stripped, host-injectable) PresentationSource seam.
    [[nodiscard]] Point PointToScreen(const Point& point) const;
    [[nodiscard]] Point PointFromScreen(const Point& point) const;

    // Visual.cs:2405 — internal void OnDpiChanged(DpiScale oldDpiScaleInfo,
    // DpiScale newDpiScaleInfo). Propagates a DPI change down the visual subtree:
    // each node re-resolves its DPI-dependent caches (headless VAML renders at a
    // single 96-DPI scale, so the observable recursion + dirty-mark is preserved
    // while the per-node scale stays identity — the host-injectable DPI seam).
    void OnDpiChanged(const DpiScale& oldDpiScaleInfo, const DpiScale& newDpiScaleInfo);

private:
    // Composes the descendent→ancestor affine into a matrix (the shared core of
    // the three public transform methods). `inverse` yields (ancestor→from).
    [[nodiscard]] static Matrix2D ComposeToAncestorMatrix(const Visual* from, const Visual* ancestor,
                                                          bool inverse);

public:
    // ===================================================================
    // D7 — the COMPOSITION/HINT REGISTER (17 members). Access column mirrors
    // WPF exactly (Visual.cs line cited per member). NOTE: C++ has a single
    // access tier, so WPF "protected internal" (family-or-assembly) and
    // "protected" both map to `protected` here; the three members whose WPF
    // SET keeps the broader property-level accessibility are documented and
    // would be `protected internal` in C++/CLI (no /clr here).
    // ===================================================================
protected:
    // VisualOpacity (double, default 1.0) — Visual.cs:3517.
    [[nodiscard]] double GetVisualOpacity() const;
    void SetVisualOpacity(double value);

    // VisualOpacityMask (Brush) — Visual.cs:3707.
    [[nodiscard]] std::shared_ptr<Brush> GetVisualOpacityMask() const;
    void SetVisualOpacityMask(std::shared_ptr<Brush> value);

    // VisualTransform (Transform) — Visual.cs:2795.
    [[nodiscard]] std::shared_ptr<Transform> GetVisualTransform() const;
    void SetVisualTransform(std::shared_ptr<Transform> value);

    // VisualEffect (Effect) — Visual.cs:2856.
    [[nodiscard]] std::shared_ptr<Effect> GetVisualEffect() const;
    void SetVisualEffect(std::shared_ptr<Effect> value);

    // VisualCacheMode (CacheMode) — Visual.cs:3327.
    [[nodiscard]] std::shared_ptr<CacheMode> GetVisualCacheMode() const;
    void SetVisualCacheMode(std::shared_ptr<CacheMode> value);

    // VisualOffset (Vector) — Visual.cs:3485.
    [[nodiscard]] Vector GetVisualOffset() const;
    void SetVisualOffset(Vector value);

    // VisualXSnappingGuidelines (DoubleCollection) — Visual.cs:3768.
    [[nodiscard]] DoubleCollection GetVisualXSnappingGuidelines() const;
    void SetVisualXSnappingGuidelines(DoubleCollection value);

    // VisualYSnappingGuidelines (DoubleCollection) — Visual.cs:3810.
    [[nodiscard]] DoubleCollection GetVisualYSnappingGuidelines() const;
    void SetVisualYSnappingGuidelines(DoubleCollection value);

    // VisualClip (Geometry) — Visual.cs:3415.
    [[nodiscard]] std::shared_ptr<Geometry> GetVisualClip() const;
    void SetVisualClip(std::shared_ptr<Geometry> value);

    // VisualBitmapEffect (BitmapEffect) [Obsolete] — Visual.cs:2972.
    [[nodiscard]] std::shared_ptr<BitmapEffect> GetVisualBitmapEffect() const;
    void SetVisualBitmapEffect(std::shared_ptr<BitmapEffect> value);

    // VisualBitmapEffectInput (BitmapEffectInput) [Obsolete] — Visual.cs:3071.
    [[nodiscard]] std::shared_ptr<BitmapEffectInput> GetVisualBitmapEffectInput() const;
    void SetVisualBitmapEffectInput(std::shared_ptr<BitmapEffectInput> value);

    // VisualScrollableAreaClip (Rect?) — Visual.cs:3387.
    [[nodiscard]] bool HasVisualScrollableAreaClip() const;
    [[nodiscard]] Rect GetVisualScrollableAreaClip() const;
    void SetVisualScrollableAreaClip(Rect value);

    // VisualEdgeMode (EdgeMode) — Visual.cs:3550.
    [[nodiscard]] EdgeMode GetVisualEdgeMode() const;
    void SetVisualEdgeMode(EdgeMode value);

    // VisualBitmapScalingMode (BitmapScalingMode) — Visual.cs:3581.
    [[nodiscard]] BitmapScalingMode GetVisualBitmapScalingMode() const;
    void SetVisualBitmapScalingMode(BitmapScalingMode value);

    // VisualClearTypeHint (ClearTypeHint) — Visual.cs:3612.
    // WPF set is the broader (protected internal) accessibility (unmodified set).
    [[nodiscard]] ClearTypeHint GetVisualClearTypeHint() const;
    void SetVisualClearTypeHint(ClearTypeHint value);

    // VisualTextRenderingMode (TextRenderingMode) — Visual.cs:3643.
    // WPF set is the broader (protected internal) accessibility (unmodified set).
    [[nodiscard]] TextRenderingMode GetVisualTextRenderingMode() const;
    void SetVisualTextRenderingMode(TextRenderingMode value);

    // VisualTextHintingMode (TextHintingMode) — Visual.cs:3674.
    // WPF set is the broader (protected internal) accessibility (unmodified set).
    [[nodiscard]] TextHintingMode GetVisualTextHintingMode() const;
    void SetVisualTextHintingMode(TextHintingMode value);

    // --- Update* drivers (WPF Visual.cs Update* — drive the composition node) --
    // Each is invoked after the corresponding Set to push the value to the
    // composition node (UpdateOpacity Visual.cs:1300, UpdateOpacityMask :1330,
    // UpdateTransform :1375, UpdateClip :1502, UpdateEffect :1420,
    // UpdateScrollableAreaClip :1544). The node binding is the composition stage
    // (DrawingContextVk group layer); these are the named seams S482/S483 fills
    // (the real `CompositionNode.Set*` calls). The pull-based encoder reads
    // `composition_values()` each frame — no parallel dirty flag (Stage 5.1).
    virtual void UpdateOpacity();
    virtual void UpdateOpacityMask();
    virtual void UpdateTransform();
    virtual void UpdateClip();
    virtual void UpdateEffect();
    virtual void UpdateScrollableAreaClip();

    // True iff any composition property changed since the last node refresh
    // (consumed by the composition stage). WPF tracks this via the composition
    // node; VAML exposes the coalesced flag.
    // [RETIRED — Stage 5.1] The Vaml-invented coalesced `composition_dirty` flag
    // + accessors were a WRITE-ONLY PHANTOM (set by every Update*, never read or
    // cleared). Composition is PULL-based: the encoder reads `composition_values()`
    // each frame, and render invalidation rides `UIElement::rendering_invalidated()`.
    // WPF's per-node dirty rides the REAL `DUCE.CompositionNode` at S482/S483 —
    // never a parallel Vaml flag. Removed rather than perpetuated.

    virtual void on_visual_parent_changed(Visual* old_parent, Visual* new_parent);

    // NOTE: NO data members — the register + structural links live in the
    // per-object side-table (Visual.cpp). This is what keeps sizeof(UIElement)
    // unchanged across the S1591 rebase.
};

} // namespace vaml
