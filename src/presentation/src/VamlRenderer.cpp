// S212 (dep:S211) — VamlRenderer implementation (vaml::presentation).
//
// The MERGE-POINT vertical-slice render host. Implements the pure decision seams
// + the CPU/merge host (create()) + the LIVE owner (create_device()). The host
// composes the S207/S208 encoder + the S211 postbox + the S210 retained renderer +
// the S173 presenter; see VamlRenderer.h for the split + the judgment + the NO-GAP.
//
// The internally-wired DrawBody (live path) owns the command-buffer record and
// runs the host's fixed render-loop steps against the presenter-owned `cmd`:
//   ConsumeMarshalled -> EncodeIfDirty(+RecordRetained) -> RecordRetained -> Recycle
// (WaitFence + SubmitPresent are the Presenter's own — it waits the in-flight
// fence before invoking the DrawBody and submits/presents after it returns true).

#include <vaml/presentation/VamlRenderer.h>

#include <vaml/core/Element.h>              // Text (the S400 real control)
// S843: drive layout through the PUBLIC UIElement::UpdateLayout() entry
// (UIElement.cs:1630-1633) — the internal LayoutManager/LayoutContext driver is
// no longer reached directly from presentation code.
#include <vaml/core/TextLayout.h>           // text_layout_plan / resolve_foreground_color
#include <vaml/presentation/dpi.h>          // S213: dpi_render_plan (physical/logical)
#include <vaml/vulkan/CommandBuffer.h>      // describe_command_buffer_begin, build_render_pass_begin
#include <vaml/vulkan/ui/MarshalledScene.h> // has_newer / consume_latest
#include <vaml/vulkan/ui/DrawingContextVk.h> // S1591/D7 render_element_to_items (the OnRender driver)

#include <array>
#include <algorithm>
#include <utility>

namespace vaml::presentation {

// ---------------------------------------------------------------------------
// Pure decision seams + the CPU core
// ---------------------------------------------------------------------------

namespace {

// Lifts the S208 2D-affine Matrix2D (layout px) into a 4x4 COLUMN-MAJOR matrix
// (the ui::Mat4 std::array<float,16> the render plan mvp uses). The 2x3 affine
//   | m11 m12  0  dx |
//   | m21 m22  0  dy |
//   |  0   0   1  0  |
//   |  0   0   0  1  |
// maps the column vector (x,y,0,1); the w column is identity.
vaml::vulkan::ui::Mat4 lift_affine_to_mat4(const vaml::Matrix2D& m) noexcept
{
    vaml::vulkan::ui::Mat4 out{};
    out[0]  = m.m11; out[1] = m.m21; out[2] = 0.0f; out[3] = 0.0f;   // col 0
    out[4]  = m.m12; out[5] = m.m22; out[6] = 0.0f; out[7] = 0.0f;   // col 1
    out[8]  = 0.0f;  out[9] = 0.0f;  out[10]= 1.0f; out[11]= 0.0f;   // col 2
    out[12] = m.dx;  out[13] = m.dy; out[14] = 0.0f; out[15]= 1.0f;  // col 3 (translation + w)
    return out;
}

// Column-major 4x4 product  C = A·B  (the ui::Mat4 convention: element [r + 4*c]).
vaml::vulkan::ui::Mat4 mat4_mul(const vaml::vulkan::ui::Mat4& a,
                                const vaml::vulkan::ui::Mat4& b) noexcept
{
    vaml::vulkan::ui::Mat4 c{};
    for (std::size_t cIdx = 0; cIdx < 4; ++cIdx)
    {
        for (std::size_t r = 0; r < 4; ++r)
        {
            float sum = 0.0f;
            for (std::size_t k = 0; k < 4; ++k)
                sum += a[r + 4 * k] * b[k + 4 * cIdx];
            c[r + 4 * cIdx] = sum;
        }
    }
    return c;
}

} // namespace

void compose_view_into_render_plan(const vaml::Matrix2D& view, dpi::RenderPlan& plan) noexcept
{
    // mvp' = To4x4(view) · mvp — the S224 rendered-view pan/zoom folded into the
    // S213 logical-canvas projection. The S213 uiScale (the DERIVED physical/
    // logical DPI scale) is LEFT UNTOUCHED, preserving the crisp invariant + the
    // S208 clip-scissor alignment. An identity view is the no-op (To4x4(identity)
    // · mvp == mvp).
    plan.mvp = mat4_mul(lift_affine_to_mat4(view), plan.mvp);
}

// ---------------------------------------------------------------------------
// Pure decision seams + the CPU core
// ---------------------------------------------------------------------------

// S1501 — the paint-background DP resolution, by REAL class chain.
//
// `Background` is owned by BOTH `Panel` (Panel.cs:132-138) and `Control`, so the
// global identity is the composite (name, ownerType) pair and the owner a given
// element resolves to is decided by its actual base chain — never by a fixed
// owner label. Before S1501 every renderer site read ("Background","Control")
// unconditionally, which made an authored Panel.Background invisible on panels
// (a StackPanel has no Control ancestor). This is the single resolution point
// for all four paint sites below.
const vaml::DependencyProperty& paint_background_property(const vaml::UIElement& element)
{
    return vaml::Panel::resolve_background_property(element);
}

vaml::Value read_paint_background(const vaml::UIElement& element)
{
    return vaml::Panel::resolve_background(element);
}

// S1591 / D7 (7 retirement; gate 4) - the type-switch render classifier
// classify_merge_element (a switch(element.gettype().value()) closed-enum
// dispatch that fabricated per-control fills) is DELETED. The live render
// authority is now UIElement::OnRender: default_visual_of() below drives
// render_element_to_items, so every DrawItem originates from an element own
// OnRender/DrawingContext output (WPF-faithful). Controls with no OnRender
// (template-driven - 6b) now draw NOTHING; their appearance is the template
// closure own (S1533 / S1552_1).

VisualOf default_visual_of()
{
    // S1591 / D7 - the OnRender driver. Run the WPF render cycle for the element
    // (IsRenderable gate -> RenderOpen -> OnRender -> Close, 2) and pack the
    // recorded DrawItems into an ElementVisual (one -> item, several -> glyphs)
    // so the S207 walker z-order / opacity / transform / clip / effect folding
    // is unchanged. No classifier, no type-switch.
    return VisualOf([](const vaml::UIElement& e) -> vaml::vulkan::ui::ElementVisual {
        std::vector<vaml::vulkan::ui::DrawItem> rendered;
        // render_element_to_items needs a mutable element (it clears the
        // RenderingInvalidated flag + touches per-instance render caches); the
        // walked tree is logically mutable here (a re-derivation).
        vaml::vulkan::ui::render_element_to_items(const_cast<vaml::UIElement&>(e), rendered);
        vaml::vulkan::ui::ElementVisual v;
        if (rendered.empty())
        {
            v.kind = vaml::vulkan::ui::MaterialKind::None;
            return v;
        }
        v.kind = vaml::vulkan::ui::MaterialKind::Solid;
        if (rendered.size() == 1u)
            v.item = rendered.front();
        else
            v.glyphs = std::move(rendered);
        return v;
    });
}

VisualOf onrender_visual_of(std::shared_ptr<const vaml::vulkan::ui::RenderResources> resources)
{
    // S1591 / D7 (item E) — thread the injected render backend into the SAME
    // OnRender-driven cycle default_visual_of() runs. The shared_ptr is captured
    // by value so the borrowed backend outlives every invocation.
    return VisualOf([resources](const vaml::UIElement& e) -> vaml::vulkan::ui::ElementVisual {
        std::vector<vaml::vulkan::ui::DrawItem> rendered;
        vaml::vulkan::ui::render_element_to_items(
            const_cast<vaml::UIElement&>(e), rendered, resources.get());
        vaml::vulkan::ui::ElementVisual v;
        if (rendered.empty())
        {
            v.kind = vaml::vulkan::ui::MaterialKind::None;
            return v;
        }
        v.kind = vaml::vulkan::ui::MaterialKind::Solid;
        if (rendered.size() == 1u)
            v.item = rendered.front();
        else
            v.glyphs = std::move(rendered);
        return v;
    });
}

void encode_visual_slice(const vaml::UIElement& root, const VisualOf& visualOf,
                         std::vector<vaml::vulkan::ui::DrawItem>& out)
{
    // Delegate to the S207 encoder (the walk + skip + grouping + z-order). The
    // visualOf seam is the material authority; a null/unset seam defaults.
    const VisualOf seam = visualOf ? visualOf : default_visual_of();
    vaml::vulkan::ui::encode_visual_tree(root, seam, out);
}

const std::vector<vaml::vulkan::ui::RenderLoopStep>& render_loop_steps() noexcept
{
    // Reuse the S210/S211 loop-plan (WaitFence -> ConsumeMarshalled -> EncodeIfDirty
    // -> RecordRetained -> SubmitPresent -> Recycle). The host's DrawBody runs the
    // same sequence; SubmitPresent/WaitFence are the Presenter's own steps.
    return vaml::vulkan::ui::render_loop_steps();
}

bool should_reencode(bool dirty) noexcept { return vaml::vulkan::ui::should_reencode(dirty); }
bool should_consume(bool hasNewer) noexcept { return vaml::vulkan::ui::should_consume(hasNewer); }
// presenter_lifetimes_ok is declared + implemented in Presenter.cpp (S173) — reused.

// ---------------------------------------------------------------------------
// The host (RAII; move-only)
// ---------------------------------------------------------------------------

std::unique_ptr<VamlRenderer> VamlRenderer::create()
{
    return std::unique_ptr<VamlRenderer>(new VamlRenderer());
}

std::unique_ptr<VamlRenderer>
VamlRenderer::create_device(const VamlRendererDeviceOptions& opts)
{
    if (!opts.loader || !opts.device || !opts.surface ||
        !presenter_lifetimes_ok(opts.loader->has_swapchain_loader(),
                                opts.loader->has_command_loader(), opts.renderPass) ||
        !opts.device->device())
        return nullptr;

    std::unique_ptr<VamlRenderer> host(new VamlRenderer());
    host->renderPass_ = opts.renderPass;
    host->clear_[0]   = opts.clearR;
    host->clear_[1]   = opts.clearG;
    host->clear_[2]   = opts.clearB;
    host->clear_[3]   = opts.clearA;

    // 1) The S210 retained scene owner (over the S206 scene spec).
    host->sceneRenderer_ =
        vaml::vulkan::ui::SceneRenderer::create(*opts.loader, *opts.device, opts.sceneSpec);
    if (!host->sceneRenderer_)
        return nullptr;

    // 2) The S173 presenter, with the DrawBody INTERNALLY wired to this host
    //    (captures `host`, which outlives the presenter it owns). `presenter.draw`
    //    is ignored/overwritten by the host's own record_draw.
    PresenterOptions optsDraw = opts.presenter;
    optsDraw.draw = [hostPtr = host.get()](void*_userData,
                                           vaml::presentation::Presenter& self,
                                           VkCommandBuffer cmd,
                                           std::uint32_t imageIndex) -> bool {
        (void)_userData;
        return hostPtr->record_draw(self, cmd, imageIndex);
    };
    host->presenter_ = vaml::presentation::Presenter::create(
        *opts.loader, *opts.device, *opts.surface, opts.renderPass, optsDraw);
    if (!host->presenter_)
        return nullptr;

    // In the live path, the UI-thread producer publishes into the SceneRenderer's
    // own postbox (which the DrawBody's consume_changes drains); this host's own
    // postbox_ stays the headless CPU-only transport.
    return host;
}

VamlRenderer::VamlRenderer() = default;
VamlRenderer::VamlRenderer(VamlRenderer&&) noexcept = default;
VamlRenderer& VamlRenderer::operator=(VamlRenderer&&) noexcept = default;
VamlRenderer::~VamlRenderer() = default;

bool VamlRenderer::set_root(vaml::UIElement* root) noexcept
{
    root_ = root;
    // A new root is never arranged yet -> a re-encode is pending.
    dirty_ = true;
    return root != nullptr;
}

void VamlRenderer::set_frame_size(float width, float height) noexcept
{
    frameW_ = width;
    frameH_ = height;
}

void VamlRenderer::set_view_transform(const vaml::Matrix2D& view) noexcept
{
    view_ = view;
    // The scene/producer tree is UNCHANGED (no re-encode — the retained buffers
    // are untouched). The view composes into the S213 plan mvp at the NEXT
    // record_draw (see record_draw below), so a present re-records the retained
    // scene with the new view mvp. The viewer's change-driven loop ticks with
    // invalidated=true every iteration, so the next present picks this up — no
    // invalidate()/re-encode required.
}

void VamlRenderer::set_visual_of(VisualOf visualOf)
{
    visualOf_ = std::move(visualOf);
}

std::uint64_t VamlRenderer::invalidate()
{
    if (!root_ || frameW_ <= 0.0f || frameH_ <= 0.0f)
        return 0;  // nothing to publish yet

    // Measure/Arrange the attached core tree at the frame size (the S123/S124
    // final_rects the encoder reads). S843: drive through the PUBLIC
    // UIElement::UpdateLayout() entry (the HOST-frame form) — measure the topmost
    // root at an unbounded height and arrange it into the full frame slot. The
    // internal driver still drains topmost-first (a leaf-only invalidation is
    // reached through the queue; the root's clean early-out no longer starves it)
    // and a DesiredSize change waterfalls to the ancestors. No-op when clean.
    root_->UpdateLayout(
        vaml::Size{ frameW_, vaml::Size::Infinite().height },
        vaml::Rect{ 0.0f, 0.0f, frameW_, frameH_ });

    // CPU-encode the arranged tree into the S206 draw list (the S207 encoder via
    // the host's visualOf seam). S1590b — encode into the PERSISTENT
    // encodeScratch_ buffer: clear() KEEPS capacity (encode_visual_tree APPENDS
    // and never clears), a floor reserve avoids first-frame incremental growth,
    // and reuse drops the per-frame std::vector<DrawItem> alloc + realloc.
    encodeScratch_.clear();
    encodeScratch_.reserve(64);  // steady-state floor; capacity is retained across frames
    encode_visual_slice(*root_, visualOf_, encodeScratch_);

    // Publish the snapshot to the LIVE SceneRenderer's postbox when present (the
    // DrawBody's consume_changes drains it), else to this host's own postbox_.
    vaml::vulkan::ui::MarshalledScene& box =
        sceneRenderer_ ? sceneRenderer_->postbox() : postbox_;
    box.mutate(encodeScratch_);
    const std::uint64_t version = box.publish();
    dirty_ = true;  // a re-encode is pending on the render side
    return version;
}

std::optional<std::uint32_t> VamlRenderer::tick(bool invalidated, bool tickDue)
{
    if (!presenter_)
        return std::nullopt;
    return presenter_->tick(invalidated, tickDue);
}

void VamlRenderer::request_resize(std::uint32_t width, std::uint32_t height)
{
    if (presenter_)
        presenter_->request_resize(width, height);
}

vaml::vulkan::SwapchainState VamlRenderer::state() const noexcept
{
    return presenter_ ? presenter_->state() : vaml::vulkan::SwapchainState::Suspended;
}

bool VamlRenderer::record_draw(vaml::presentation::Presenter& self,
                               VkCommandBuffer cmd, std::uint32_t imageIndex)
{
    const vaml::vulkan::VulkanLoader& vk = self.loader();
    if (!cmd || !renderPass_ || !sceneRenderer_)
        return false;

    // The acquired image's framebuffer.
    const vaml::vulkan::Framebuffer* fb = self.machine().framebuffer(imageIndex);
    if (!fb)
        return false;

    // Own the command-buffer record: reset + begin, then begin the render pass
    // against the acquired framebuffer (the S166 build_render_pass_begin).
    if (vk.vkResetCommandBuffer(cmd, /*flags=*/0) != VK_SUCCESS)
        return false;
    const auto begin = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS)
        return false;

    const VkExtent2D extent = self.extent();

    // S592 — PER-WINDOW CLEAR ALPHA + BACKGROUND COMPOSITION: the clear is DERIVED
    // from the resolved Window.Background + AllowsTransparency (the WPF
    // HwndTarget.SetBackgroundColor mirror) via the PURE clear::decide_clear
    // seam — NOT the (now-superseded) hard clear_[4]/host constant.
    //   * Window root: read AllowsTransparency (Bool, owner "Window") +
    //     Background (shared Color DP) and call decide_clear.
    //   * Non-Window root: decide_clear(false, nullptr) = alpha 0, no crash.
    clear::ClearValue decided{ 0.0f, 0.0f, 0.0f, 0.0f };
    if (const auto* windowRoot = dynamic_cast<const vaml::Window*>(root_))
    {
        const bool allows = windowRoot->Get(::vaml::ids::Window::AllowsTransparency).get<bool>();
        // The WPF null-Background mirror: a Window.Background is "resolved" only
        // when AUTHORED (a local value) — the shared "Background" Color DP's
        // default opaque black is NOT a resolved background (WPF Window.Background
        // defaults null). `has_local_value` detects the authored-local case; an
        // inherited/template value is beyond this horizontal slice (recorded NO-GAP).
        const vaml::Value wbg = read_paint_background(*windowRoot);
        // S643b-1: an authored Background is a Brush OBJECT (or the legacy
        // BrushId seam) — use the object resolver for both.
        const bool authored =
            windowRoot->has_local_value(paint_background_property(*windowRoot).property_id()) &&
            (wbg.type() == vaml::ValueType::Brush || wbg.type() == vaml::ValueType::BrushId);
        vaml::Color bgColor{ 0, 0, 0, 0 };
        const vaml::Color* resolved = nullptr;
        if (authored)
        {
            bgColor = vaml::resolve_foreground_brush(*windowRoot, wbg)->color();
            resolved = &bgColor;
        }
        decided = clear::decide_clear(allows, resolved);
    }
    else
    {
        decided = clear::decide_clear(false, nullptr);  // non-Window root -> WPF null-Background rule (alpha 0)
    }
    const float clearColor[4] = { decided.r, decided.g, decided.b, decided.a };
    const auto clear = vaml::vulkan::describe_clear_value(clearColor);
    const auto rpBegin = vaml::vulkan::build_render_pass_begin(
        renderPass_, fb->framebuffer(), extent, clear,
        self.machine().depth_format().has_value(),
        /*hasResolve=*/false);
    vk.vkCmdBeginRenderPass(cmd, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    // The fixed loop steps the render side runs (the S210/S211 contract):
    // ConsumeMarshalled -> EncodeIfDirty(+RecordRetained) -> RecordRetained -> Recycle.
    // SceneRenderer::consume_changes drains the postbox ONCE; on a newer version it
    // re-encodes via set_scene (EncodeIfDirty); record() records the RETAINED buffers
    // (no re-encode) and recycle() advances the S209 fence-driven pool.
    const bool consumed = sceneRenderer_->consume_changes();
    (void)consumed;  // an idle frame simply records the retained buffers unchanged

    // S213 — the DPI/framebuffer-scale render plan: the LOGICAL frame (frameW/H_,
    // the host's set_frame_size = the uiScale consumer's logical extent) mapped onto
    // the PHYSICAL framebuffer (the presenter's swapchain extent). uiScale = derived
    // physical/logical (NEVER set independently — dpi.h), so the S208 clip scissor
    // aligns with the scaled geometry at the physical viewport: 1 logical px renders
    // at exactly `framebufferScale` physical px (high-DPI crisp). This replaces the
    // no-arg `record(cmd)` (which used extent/uiScale 1, ignoring the DPI gap).
    const dpi::RenderPlan plan = dpi::dpi_render_plan(
        extent.width, extent.height, frameW_, frameH_);
    // S224 — RENDERED-VIEW PAN & ZOOM: compose the viewer-level view transform
    // (the S208 Matrix2D set via set_view_transform) into the S213 render-plan mvp
    // so the WHOLE retained scene pans/zooms together at the MVP level. The S213
    // uiScale (the derived DPI scale) is untouched — the DPI crisp invariant + the
    // S208 clip-scissor alignment hold under any view mvp.
    dpi::RenderPlan viewPlan = plan;
    compose_view_into_render_plan(view_, viewPlan);
    const bool recorded = sceneRenderer_->record(cmd, viewPlan.mvp, viewPlan.uiScale);
    lastFramebufferScale_ = plan.uiScale;   // S213 observability + the S213_1 dpiScale input
    if (recorded)
        sceneRenderer_->recycle(VK_NULL_HANDLE);

    vk.vkCmdEndRenderPass(cmd);
    if (vk.vkEndCommandBuffer(cmd) != VK_SUCCESS)
        return false;
    return recorded;
}

} // namespace vaml::presentation
