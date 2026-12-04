// S207 — Scene→command-buffer encoder implementation: walks the REAL core
// visual tree and produces the S206 DrawItem list (draw list by material,
// z-order via tree order). See UiSceneEncoder.h for the split + the feed
// contract + NO-GAP + LIFETIMES.
//
// The encoder is pure glue over (a) the REAL core visual tree (UIElement +
// children() + walk(), the S121 surface; Visibility, the S120 DP) and (b) the
// S206 pure decision seams (DrawItem + ui_item_degenerate + the rect/glyph
// constructors). It emits z-ordered, material-grouped items in exactly the
// order UiScene::set_items + batch_plan consume.

#include <vaml/vulkan/ui/UiSceneEncoder.h>

namespace vaml::vulkan::ui {

MaterialKind classify_element(const vaml::UIElement& element) noexcept
{
    // S1589 (dep:S1586) D5 — O(1) render dispatch. The material authority for
    // the S207 "draw list by material" grouping, now a SINGLE
    // switch(element.gettype().value()) jump-table (the S1585 open-numeric type
    // id) instead of the ~15-deep dynamic_cast chain. NO RTTI. Each case is the
    // exact type-id of one concrete element class; a plain container / base
    // UIElement contributes NO material (default -> None). The S400 real
    // per-control material and the S400_1/S401-S494 control arms are preserved
    // 1:1 below (each comment records its sprint). Real controls replace this
    // seam in place (kept-and-extended, never silently backfilled). A host
    // element that WANTS a draw supplies its own ElementVisual via the encoder's
    // `visualOf` callback; classify_element is the default for unhandled
    // elements.
    switch (element.gettype().value())
    {
    // S400 / 11k-1: TextBlock -> SDF glyph-quad material.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::TextBlock):
        return MaterialKind::Text;
    // S400_1: Icon -> MONOCHROME (TintMode default Monochrome).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Icon):
        return MaterialKind::Monochrome;
    // S401: Button -> SOLID (default fill quad; S364 visual states swap it).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Button):
        return MaterialKind::Solid;
    // S402: TextBox -> SOLID (edit-field fill; glyphs are the S409_1 viewer).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::TextBox):
        return MaterialKind::Solid;
    // S403/S404/S405: Slider / CheckBox / ScrollViewer -> SOLID. CheckBox owns
    // no DP so it carries an open-band builtin type id (see ElementType.h).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Slider):
    case static_cast<std::uint16_t>(vaml::builtin_type_ids::CheckBox):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ScrollViewer):
        return MaterialKind::Solid;
    // Sprint 11c (S470-S473): DockPanel + the selection controls -> SOLID.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::DockPanel):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::RadioButton):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ComboBox):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ListBox):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ListView):
        return MaterialKind::Solid;
    // S481: Border -> BORDER material (the S205 border_rect pipeline).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Border):
        return MaterialKind::Border;
    // S483: Image -> MONOCHROME (the S400_1 icon asset pipeline).
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Image):
        return MaterialKind::Monochrome;
    // S480 Label / S482 Rectangle-Ellipse-Line / S484 ProgressBar / S485
    // PasswordBox / GroupBox / Expander / Separator / StatusBar -> SOLID.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Label):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Rectangle):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Ellipse):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Line):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ProgressBar):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::PasswordBox):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::GroupBox):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Expander):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Separator):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::StatusBar):
        return MaterialKind::Solid;
    // 11k-2: RepeatButton / ScrollBar / ToolBar / ToolBarTray -> SOLID.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::RepeatButton):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ScrollBar):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ToolBar):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ToolBarTray):
        return MaterialKind::Solid;
    // Viewbox -> its CONTENT child's material; the decorator itself is None.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Viewbox):
        return MaterialKind::None;
    // Sprint 11e (S490-S495): TabControl / TabItem / Menu / MenuItem /
    // ContextMenu / ToolTip / Popup / GridSplitter / DataGrid -> SOLID.
    case static_cast<std::uint16_t>(vaml::OwnerIDS::TabControl):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::TabItem):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Menu):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::MenuItem):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ContextMenu):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::ToolTip):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::Popup):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::GridSplitter):
    case static_cast<std::uint16_t>(vaml::OwnerIDS::DataGrid):
        return MaterialKind::Solid;
    default:
        return MaterialKind::None;
    }
}

// S208 effective opacity — the S208 Opacity seam, honored at the renderer. The
// WPF compositor-subtree model (S822 dep:S821): WPF reaches a subtree's alpha by
// COMPOSITION — `base.VisualOpacity` (UIElement.cs:2689-2691) multiplies down
// the visual-ancestor chain, so a child under an Opacity=0.5 panel renders at
// 0.5 × its own opacity. Opacity is registered with PropertyFlags::None (NOT
// inherited), so each element's opacity() reads ONLY its OWN local (default
// 1.0); there is therefore no DP-inheritance cascade to double-count, and the
// genuine WPF-observable subtree result is the render-tree ancestor-chain
// PRODUCT at encode time: effective_opacity(e) = Π opacity(x) over the visual-
// ancestor chain INCLUDING e. This is exactly the number the renderer
// multiplies into the item alpha. Pure + headless-testable.
double effective_opacity(const vaml::UIElement& element) noexcept
{
    double product = 1.0;
    for (const vaml::DependencyObject* cur = &element; cur != nullptr; cur = cur->parent())
    {
        const auto* ue = dynamic_cast<const vaml::UIElement*>(cur);
        if (ue == nullptr)
        {
            break;  // a non-UIElement ancestor cannot participate in the tree
        }
        product *= ue->opacity();
    }
    return product;
}

namespace {
// S208/S823/S833: marks an emitted DrawItem with the element's render state —
// the per-element Model (the RESOLVED RenderTransform) + the Clip.
//
// S833 (dep:S832) — CONDITIONAL render-slot clip. The clip is emitted ONLY when
// the element's arrange reported `needs_clip()` (the S832 NeedsClipBounds
// mirror). A FITTING element is NOT clipped — `clipActive` stays false, so the
// existing S206/S207 batching is preserved (unchanged). WPF ground truth: the
// layout clip is triggered solely by `NeedsClipBounds || ClipToBounds`
// (FrameworkElement.GetLayoutClip, FE.cs:4862-4872); a RenderTransform is NOT a
// trigger (it never sets NeedsClipBounds) and GetLayoutClip returns `null` for a
// fitting element (base UIElement.GetLayoutClip, UIElement.cs:3322-3333). The
// clip RECT is the WPF GetLayoutClip rectangular result — the SLOT-CLIENT window
// `{slot.x+ml, slot.y+mt, inset, inset}` (clip_rect()), NOT final_rect() (which
// may EXCEED the slot; clipping it to itself would be a no-op for the overflow
// case — exactly the bug S833 closes). S834 (RESOLVED) OR's the real
// `ClipToBounds` Bool DP into the trigger — the gate is now
// `needs_clip() || clip_to_bounds()` (WPF `NeedsClipBounds || ClipToBounds`);
// the math (which rect) is unchanged. A `ClipToBounds="true"` element whose
// content FITS is therefore STILL clipped to its slot-client window (the
// forced-mode case, FE.cs:4874/4917-4923).
//
// S823 — RenderTransformOrigin (Point, default (0,0), NOT inherited): the
// transform operates about the normalized-fraction center. The WPF ArrangeCore
// fold (UIElement.cs:1253-1296) is `T(−originPx) · M · T(+originPx)` with
// `originPx = (fr.width·origin.x, fr.height·origin.y)`, plus two runtime guards:
// identity transform -> NO fold at all; zero origin -> NO origin terms. This is
// the ENCODE-boundary finite-validity gate too: a non-finite resolved matrix is
// folded defensively (is_transform_valid false -> treated as identity so NaN/Inf
// geometry can never crash the vertex/build path) — the finite-validity gate
// VAML keeps stays HERE, never at the DP Set (WPF accepts any Transform).
void apply_element_render_state(const vaml::UIElement& element, DrawItem& item) noexcept
{
    // Resolve the Transform object's matrix (default identity for null/shared).
    vaml::Matrix2D model = vaml::Matrix2D::identity();
    const std::shared_ptr<vaml::Transform> tf = element.render_transform();
    if (tf)
    {
        model = tf->matrix();
    }

    // S823 ENCODE-BOUNDARY finite-validity gate (RE-SCOPED here, NOT the DP Set):
    // a non-finite resolved matrix is WPF-legal at Set but must never reach the
    // rasterizer — fall back to identity (defensive fold, never a crash).
    if (!is_transform_valid(model))
    {
        model = vaml::Matrix2D::identity();
    }

    // S823 RenderTransformOrigin — WPF ArrangeCore fold (UIElement.cs:1253-1296):
    // identity -> NO fold; zero origin -> NO origin terms. Otherwise
    // M' = T(−originPx)·M·T(+originPx), originPx = (fr.width·ox, fr.height·oy).
    const vaml::Point origin = element.render_transform_origin();
    if (!is_transform_identity(model))
    {
        // S841: the fold origin is a fraction of the INK (WPF RenderSize), not
        // the arrange slot — equivalently identical while ink == slot.
        const vaml::Size fr = element.render_size();
        if (origin.x != 0.0f || origin.y != 0.0f)
        {
            const float ox = fr.width * origin.x;
            const float oy = fr.height * origin.y;
            // T(−o)·M·T(+o): row-vector/post-multiply — translate to origin, apply
            // M, translate back (WPF ArrangeCore's exact composition order).
            model = vaml::multiply(vaml::Matrix2D::translation(-ox, -oy),
                                   vaml::multiply(model, vaml::Matrix2D::translation(ox, oy)));
        }
    }

    item.model = model;

    // S833/S834 — the CONDITIONAL render-slot clip. Emit a scissor ONLY when the
    // arrange reported NeedsClipBounds (S832) OR the element opted into the
    // forced-mode ClipToBounds (S834) — WPF's `NeedsClipBounds || ClipToBounds`
    // (FE.cs:4874). A fitting element with ClipToBounds false leaves clipActive
    // false (WPF GetLayoutClip returns null -> unchanged batching). The scissor
    // target is the WPF GetLayoutClip rectangular result — the slot-client
    // window (clip_rect()), NOT final_rect() (final_rect may exceed the slot, so
    // clipping it to itself would clip nothing).
    if (element.needs_clip() || element.clip_to_bounds())
    {
        const vaml::Rect cr = element.clip_rect();
        if (cr.width > 0.0f && cr.height > 0.0f)
        {
            item.clipActive = true;
            item.clipX = cr.x;
            item.clipY = cr.y;
            item.clipW = cr.width;
            item.clipH = cr.height;
        }
    }
}
} // namespace

DrawItemKind material_to_draw_kind(MaterialKind kind) noexcept
{
    switch (kind)
    {
    case MaterialKind::Border:     return DrawItemKind::BorderRect;
    case MaterialKind::Text:       return DrawItemKind::TextGlyph;
    case MaterialKind::Monochrome: // a mask quad; the monochrome-tint fragment consumes it
    case MaterialKind::Solid:
    case MaterialKind::None:
    default:                       return DrawItemKind::SolidRect;
    }
}

void append_effect_draws(const vaml::Effect* effect,
                         const vaml::UIElement& element,
                         const ElementVisual& visual,
                         std::vector<DrawItem>& out) noexcept
{
    if (effect == nullptr)
        return;
    // Only DropShadowEffect contributes a shadow draw here; BlurEffect passes
    // through (its offscreen blur is the NO-GAP forward token).
    const auto* ds = dynamic_cast<const vaml::DropShadowEffect*>(effect);
    if (ds == nullptr || visual.kind == MaterialKind::None)
        return;

    // S841: the drop-shadow box is the element's INK (drawable) box.
    const vaml::Rect r = element.ink_rect();
    if (r.width <= 0.0f || r.height <= 0.0f)
        return;

    // The WPF-faithful offset + tint (core seams).
    double dx = 0.0, dy = 0.0;
    drop_shadow_offset(ds->direction(), ds->shadow_depth(), dx, dy);
    const vaml::Color tint = drop_shadow_color(ds->color(), ds->opacity());
    const float a = static_cast<float>(tint.a) / 255.0f;
    // The shadow quad: the element's box OFFSET by the shadow offset, drawn
    // BEHIND (appended before the element's own quad — z-order via tree order).
    DrawItem shadow = solid_rect(
        r.x + static_cast<float>(dx), r.y + static_cast<float>(dy), r.width, r.height,
        Color4{ static_cast<float>(tint.r) / 255.0f,
                static_cast<float>(tint.g) / 255.0f,
                static_cast<float>(tint.b) / 255.0f,
                a });
    apply_element_render_state(element, shadow);
    out.push_back(shadow);
}

std::uint32_t MaterialGroupCount(std::span<const DrawItem> items) noexcept
{
    // S208 note: this counts CONTIGUOUS same-MATERIAL runs (the S207 "draw list
    // by material" proof). batch_plan additionally splits a same-material run on
    // a Clip boundary (a batch sets ONE scissor), so for a clipped list
    // MaterialGroupCount <= batch_count. The S208 grouping tests assert this
    // relationship directly (the scene batch count is the authoritative draw
    // count; MaterialGroupCount is the material-run lower bound).
    std::uint32_t groups = 0u;
    DrawItemKind last = DrawItemKind::SolidRect;
    bool haveLast = false;
    for (const DrawItem& item : items)
    {
        if (ui_item_degenerate(item))
            continue;  // skipped (mirror batch_plan) — carries no material run
        const DrawItemKind k = item.kind;
        if (!haveLast || k != last)
        {
            ++groups;  // a NEW contiguous same-material run
            last = k;
            haveLast = true;
        }
        // else: same kind as the previous run -> the run continues (no new group)
    }
    return groups;
}

const std::vector<VisualWalkStep>& visual_walk_steps() noexcept
{
    static const std::vector<VisualWalkStep> plan = {
        VisualWalkStep::Classify,
        VisualWalkStep::SkipNone,
        VisualWalkStep::SkipCollapsed,
        VisualWalkStep::SkipDegenerate,
        VisualWalkStep::Append,
    };
    return plan;
}

void encode_visual_tree(const vaml::UIElement& root,
                        const std::function<ElementVisual(const vaml::UIElement&)>& visualOf,
                        std::vector<DrawItem>& out)
{
    // Depth-first PRE-ORDER walk over the REAL core visual tree. S1590b THREADS
    // the S822 compositor ancestor-chain opacity product AND the WPF visibility-
    // prune flag DOWN the traversal (O(1) per element — NO per-ancestor up-walk,
    // NO dynamic_cast). WPF ground truth: `pushOpacity()` pushes VisualOpacity
    // only when Visible (UIElement.cs:2687-2689) and `ensureInvisible()` sets it
    // to 0 for BOTH Hidden AND Collapsed (UIElement.cs:3023); VisualOpacity
    // composes down the whole subtree, so a non-Visible element contributes no
    // draw AND prunes its subtree. The one-arg UIElement::walk is unchanged.
    root.walk([&](vaml::UIElement& element, double effectiveOpacity,
                  bool hiddenAncestor) {
        // WPF visibility prune (S1590a semantics, Threaded in S1590b): THIS
        // element or any visual ancestor Hidden/Collapsed => draw nothing and
        // prune the whole subtree (VisualOpacity 0 composes down — UIElement.cs:
        // 3023). This supersedes the old Collapsed-only, self-only skip (which
        // let a Hidden element draw at full opacity and let a Collapsed parent's
        // subtree still emit — both real WPF divergences, now closed).
        if (hiddenAncestor)
            return;

        // Classify -> ElementVisual via the caller's `visualOf` callback (the
        // material authority seam; real controls replace it at S400/S364).
        ElementVisual visual = visualOf(element);

        //   1. SkipNone: None material -> contribute nothing (subtree still walks)
        if (visual.kind == MaterialKind::None)
            return;

        // S409_1 — MULTI-GLYPH text: a TextBlock whose visual carries a non-empty
        // glyph list renders EVERY glyph quad (N glyphs = N DrawItems), replacing
        // the single `item`. The degenerate-skip rule then applies PER GLYPH
        // (a degenerate glyph is skipped; non-degenerate ones still draw). When
        // the glyph list is empty we fall through to the single-item contract.
        const bool multiGlyph = !visual.glyphs.empty();
        if (multiGlyph)
        {
            // S208 Opacity: fold the element's THREADED effective opacity into
            // EVERY glyph (a zero-opacity Text renders nothing). The S208
            // RenderTransform+Clip fold applies per glyph too (a needs_clip Text
            // clips each quad to the slot-client window — S833; a fitting Text
            // stays unclipped). The S511 drop-shadow is emitted once behind the
            // glyph block (the block's z-order host).
            const float op = static_cast<float>(effectiveOpacity);
            append_effect_draws(element.effect(), element, visual, out);
            for (DrawItem& glyph : visual.glyphs)
            {
                glyph.a *= op;
                apply_element_render_state(element, glyph);
                if (ui_item_degenerate(glyph))
                    continue;  // per-glyph skip rule
                out.push_back(glyph);
            }
            return;
        }

        // Single-item degenerate-skip rule (unchanged contract).
        if (ui_item_degenerate(visual.item))
            return;

        // S208 Opacity: fold the THREADED effective opacity (the ancestor-chain
        // product, accumulated O(1) down the walk) into the item alpha. A zero-
        // opacity element keeps alpha 0 (no visible draw) but its subtree still
        // walked above. The folded alpha feeds ui_batch_key's color, so distinct
        // alphas -> distinct batches.
        visual.item.a *= static_cast<float>(effectiveOpacity);

        // S208 RenderTransform + Clip: fold the per-element Model into the item
        // and (S833) mark the clip to the slot-client window ONLY when the
        // element reported needs_clip — a fitting element stays unclipped.
        apply_element_render_state(element, visual.item);

        // S511 — EFFECT: when the element carries a DropShadowEffect, emit the
        // offset translucent shadow quad BEHIND the element's own draw (z-order
        // via tree order — the shadow is appended first, so the element paints
        // over it). BlurEffect passes through (NO-GAP).
        append_effect_draws(element.effect(), element, visual, out);

        //   4. Append: the element contributes its draw (in tree/z-order).
        out.push_back(visual.item);
    });
}

} // namespace vaml::vulkan::ui
