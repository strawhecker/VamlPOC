#pragma once
// S640a (dep:S640) — vaml::presentation::RenderTarget: WRITE THE RENDER TO AN AREA
// OF MEMORY (vaml::presentation::RenderTarget; the root of S641's compliance scanner).
//
// The driver mandate (verbatim): "write the result of rendering to an area of
// memory". S640a renders the RETAINED scene (the S212 `encode_visual_slice`
// producer path) to an OFFSCREEN image via the SAME UiScene/Vulkan pipeline as the
// window (byte-faithful, ZERO drift — a separate pipeline is REJECTED), then
// `copy_image_to_buffer` -> a CPU `ImageBuffer { width, height, std::vector<uint8_t>
// BGRA }`. The ImageBuffer is the ACTUAL GPU-emitted output (NOT a CPU re-raster,
// NOT a doctest re-statement) — the authoritative scrape source S641 consumes.
//
// "SAME PIPELINE, ZERO DRIFT" = REUSE of the same VkPipeline HANDLES. The window's
// retained SceneRenderer is built over a vaml::vulkan::ui::UiScene::Spec whose
// handles (the three kind pipelines sdf/solid/border + the SHARED pipeline layout +
// set layout + the atlas view/sampler) are render-pass-COMPATIBLE with any
// color-only render pass using the same SRGB color format + geometry. RenderTarget
// therefore:
//   * BORROWS the SAME three pipeline handles + shared layout + set layout + atlas
//     from the spec (never re-authors a pipeline),
//   * creates ITS OWN offscreen render pass compatible with them (color-only,
//     B8G8R8A8_SRGB, MSAA 1) + its own framebuffer + its own RETAINED SceneRenderer
//     built over the SAME spec.
// Because the offscreen attachment uses the same SRGB format, the stored bytes the
// sRGB hardware encodes are byte-faithful to what the window would present on those
// same pipelines (the sRGB-encoded values copy_image_to_buffer reads back).
//
// RESIZE-BUFFER pattern (the driver's external oversubscribed model): RenderTarget
// owns ONE oversized offscreen VkImage + framebuffer, so a logical resize WITHIN
// capacity reuses it (recompute extent + copy region — NO image/framebuffer/
// swapchain churn). Only an exceed-capacity resize GROWS the image once. The CPU
// side honors the external app's oversized `ImageBuffer` the same way
// (`image_buffer_ensure_capacity` reuses the std::vector, only re-allocating when it
// MUST grow — never shrinks). The policy is exposed as PURE seams (resize_buffer_
// decision / offscreen_extent_at / image_buffer_ensure_capacity) so it is
// headless-ctestable on both CI lanes with NO Vulkan runtime.
//
// ZERO NEW LOCKS (ADR-018): single-threaded record + copy on the render thread; the
// retained SceneRenderer's S209 fence is the sync primitive.
//
// SPLIT (the standing S162/S200/S206/S212 precedent):
//   * PURE DECISION SEAMS (headless-testable, NO Vulkan runtime) —
//       Impl::ImageBuffer { width, height, std::vector<uint8_t> bgra }  (the CPU result)
//       offscreen_format_for(windowFormat)     (the offscreen target reuses the SRGB format)
//       offscreen_extent_at(logicalW, logicalH, capW, capH)  (the clamped record viewport)
//       resize_buffer_decision(capW, capH, newW, newH)  (reuse-within-cap vs grow)
//       image_buffer_ensure_capacity(ImageBuffer&, w, h) (the external-app RESIZE-BUFFER)
//       offscreen_copy_region(w, h, rowPitch)  (the copy region honoring rowPitch)
//       render_target_loop_steps()             (the fixed per-render sequence)
//     These PROVE the offscreen render + resize-buffer contract in ctest WITHOUT a
//     live Vulkan runtime (the S640a proof surface — both CI lanes).
//   * `RenderTarget::create(...)` — the REAL live owner (RAII, move-only): owns the
//     oversized offscreen image/memory/view + the compatible render pass +
//     framebuffer + command pool/buffer + host-visible staging buffer + a RETAINED
//     SceneRenderer over the SAME scene spec, and records + copies the GPU output
//     into an ImageBuffer. Device-backed ([both apps, not CI] per the S206/S210
//     precedent; the REAL GPU proof is the S641 script-driven lane).
//
// NO-GAP recorded (not silent): the GPU script render -> ImageBuffer -> scan/compare
// is **S641's** job (S641 consumes this ImageBuffer as the ACTUAL GPU-emitted
// output, per the roadmap); the WPF reference emitter is S640b; the scanner is S641.
// ZERO MINIMAL REAL introduced here — ImageBuffer + every seam + the owner are real,
// permanent, kept-and-extended ADR-021 surface.

#include <vaml/vulkan/Vulkan.h>
#include <vaml/vulkan/Device.h>
#include <vaml/vulkan/VulkanLoader.h>
#include <vaml/vulkan/ui/UiScene.h>
#include <vaml/vulkan/ui/SceneRenderer.h>
#include <vaml/vulkan/ui/UiSceneEncoder.h>   // ElementVisual, encode_visual_tree
#include <vaml/vulkan/ui/GroupComposite.h>   // CompositeNode (the composition-node node properties)
#include <vaml/vulkan/ui/MarshalledScene.h>  // MarshalledScene (the S211 postbox)
#include <vaml/vulkan/quad/QuadPipeline.h>   // quad::Mat4 (the composite world matrix)

#include <vaml/core/UIElement.h>             // vaml::UIElement (the core visual tree)
#include <vaml/core/Transform.h>             // vaml::Matrix2D (node transform)

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#ifndef VAML_PRESENTATION_EXPORT
#  define VAML_PRESENTATION_EXPORT
#endif

namespace vaml::presentation {

class RenderTarget;  // fwd: Impl::LayerCompositeInput references the source layer

// ---------------------------------------------------------------------------
// PURE DECISION SEAMS (headless-testable; no Vulkan runtime required)
// ---------------------------------------------------------------------------

// Table-of-contents namespace for S640a internals (kept public + linkable so the
// headless test proves the offscreen render + resize-buffer decision layer on both
// CI lanes with NO Vulkan runtime — the S162/S200 precedent).
namespace Impl {

// The CPU result of `RenderTarget::render_to`: the GPU-emitted BGRA pixel array at
// `width` x `height`. The SAME CPU surface S641 consumes as the authoritative scrape
// source. `bgra` has exactly width*height*4 bytes after a successful render_to.
// REAL permanent public type (ADR-021) — NOT MINIMAL REAL.
struct ImageBuffer
{
    std::uint32_t width  = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> bgra;   // BGRA, bottom-up? NO — row 0 = the image's top row
};

// The bytes a fully-filled ImageBuffer needs: width*height*4 (BGRA). Pure.
VAML_PRESENTATION_EXPORT std::size_t image_buffer_bytes(std::uint32_t width, std::uint32_t height) noexcept;

// The OFFSCREEN target format: the SAME SRGB format as the window's swapchain (so
// the offscreen image stores the same sRGB-encoded bytes the window presents — the
// byte-faithful zero-drift pairing). `windowFormat` is the S164 swapchain color
// format. Returns `windowFormat` verbatim when it is an SRGB format
// (vaml::vulkan::quad::is_srgb_format); returns VK_FORMAT_UNDEFINED otherwise (the
// S640a Guard: RenderTarget::create REJECTS a non-SRGB color format). Pure + headless.
VAML_PRESENTATION_EXPORT VkFormat offscreen_format_for(VkFormat windowFormat) noexcept;

// The record VIEWPORT/EXTENT: the LOGICAL render size (logicalW x logicalH) CLAMPED
// to the oversized offscreen buffer's capacity (capW x capH) — the render never
// exceeds the buffer (the resize-buffer contract's within-capacity reuse). Non-positive
// logical/negative capacity values are GUARDED to 1x1 (a zero/negative offscreen has
// no renderable area). Pure + headless.
VAML_PRESENTATION_EXPORT VkExtent2D
offscreen_extent_at(std::uint32_t logicalW, std::uint32_t logicalH,
                    std::uint32_t capW, std::uint32_t capH) noexcept;

// The RESIZE-BUFFER DECISION: true iff the oversized offscreen buffer must GROW to
// fit the new logical size (newW > capW OR newH > capH). FALSE = the new size fits
// WITHIN capacity -> the buffer is REUSED (zero image/framebuffer/swapchain churn —
// the driver's "avoid swapchain churn" mandate). A non-positive new size never forces
// a grow (returns false). Pure + headless.
VAML_PRESENTATION_EXPORT bool
resize_buffer_decision(std::uint32_t capW, std::uint32_t capH,
                       std::uint32_t newW, std::uint32_t newH) noexcept;

// The external-app RESIZE-BUFFER contract on the CPU side: ensures `out` has room for
// w x h BGRA pixels. REUSES the oversized `bgra` std::vector when it already holds
// enough bytes (no re-allocation, never shrinks — the "reuse an oversized buffer"
// mandate); re-allocates ONLY when it MUST grow to w*h*4. Sets out.width/out.height
// and returns `out`. Pure + headless.
VAML_PRESENTATION_EXPORT Impl::ImageBuffer&
image_buffer_ensure_capacity(Impl::ImageBuffer& out, std::uint32_t w, std::uint32_t h) noexcept;

// The COPY REGION: the offscreen image is copied TIGHTLY PACKED (bufferRowLength /
// bufferImageHeight = 0 -> the copy engine uses imageExtent width/height in texels).
// This is the ONLY correct readback form: the image is VK_IMAGE_TILING_OPTIMAL, so
// vkGetImageSubresourceLayout's rowPitch is not a usable linear stride, and
// VkBufferImageCopy.bufferRowLength is measured in TEXELS, not bytes. The CPU side
// then reads a tight w*h*4 block (no per-row padding). `w`/`h` are the copy extent
// (the clamped record size); `bufferOffset` is the staging-buffer byte offset. The
// `rowPitch` parameter is retained for API stability and deliberately ignored.
VAML_PRESENTATION_EXPORT VkBufferImageCopy
offscreen_copy_region(std::uint32_t w, std::uint32_t h,
                      std::uint32_t rowPitch, VkDeviceSize bufferOffset = 0u) noexcept;

// The S640a fixed per-render LOOP STEPS (the S210/S212 loop-plan precedent): the
// ordered sequence a `render_to` runs ONCE per offscreen snapshot.
enum class RenderTargetLoopStep
{
    EncodeIfDirty,   // set_scene the retained SceneRenderer only when dirty
    RecordRetained,  // record the retained buffers onto the offscreen command buffer
    CopyToBuffer,    // vkCmdCopyImageToBuffer -> flush host-visible -> ImageBuffer
};

// The fixed ordered per-render sequence (see RenderTargetLoopStep). Every step runs
// per render_to; the [EncodeIfDirty] branch is conditional (only when the scene
// changed). Pure + headless.
VAML_PRESENTATION_EXPORT const std::vector<Impl::RenderTargetLoopStep>& render_target_loop_steps() noexcept;

// ---------------------------------------------------------------------------
// S1591 (Stage 3.3 remainder) — node-property composition seams (headless).
// A `CompositeNode` (GroupComposite.h) carries the WPF `DUCE.CompositionNode`
// node properties the group composite applies to a whole flattened sub-tree:
// SetAlpha (alpha), SetTransform (transform), SetOffset (offset, AFTER the
// transform), SetClip (clip), SetScrollableAreaClip (scrollClip). These pure
// seams turn those properties into the (world matrix, scissor) the GPU composite
// pass feeds the fullscreen-quad draw, so `composite_node_from` reproduces the
// reference `composite_tree` math on the device. NO Vulkan runtime required.
// ---------------------------------------------------------------------------

// A logical-space clip rectangle (WPF root coords, top-left origin, y-DOWN —
// the ui_projection convention this renderer uses). `active==false` = no clip.
struct ClipRect
{
    bool  active = false;
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
};

// The intersection of two logical clip rects (an inactive rect is the identity
// for the intersection; two inactive -> inactive). A degenerate intersection
// (zero/negative extent) stays ACTIVE with a non-positive extent — the scissor
// mapper then yields a zero-area scissor (the node's sub-tree is fully culled).
// Pure + headless.
VAML_PRESENTATION_EXPORT ClipRect
clip_rect_intersect(const ClipRect& a, const ClipRect& b) noexcept;

// Maps a logical clip rect onto a Vulkan framebuffer scissor over an
// `extentW` x `extentH` target. The renderer's projection flips logical y onto
// the NDC-y-down framebuffer, so framebuffer row = extentH-1-logicalY; the
// scissor rows for logical [y, y+h] are [extentH-(y+h), extentH-y]. Clamped to
// the framebuffer; an inactive/empty clip yields the FULL extent scissor. Pure +
// headless (asserted on both CI lanes).
VAML_PRESENTATION_EXPORT VkRect2D
clip_rect_to_scissor(const ClipRect& c, std::uint32_t extentW, std::uint32_t extentH) noexcept;

// The composite WORLD matrix (column-major Mat4) that maps a SOURCE layer's
// LOCAL pixel coordinates (0..W, 0..H) into the DEST pixel space under a node's
// `VisualTransform` (CompositionNode.SetTransform), then its `VisualOffset`
// (SetOffset — a parent-space translation applied AFTER the transform, WPF
// TransformToOuterSpace: `m = transform; m.Translate(offset)`). An identity
// transform + zero offset yields the identity matrix (the fast path: mvp ==
// ui_projection, unchanged pixels). The affine is embedded in a 4x4 (z/w
// identity), column-vector convention (`v' = M * v`). Pure + headless.
VAML_PRESENTATION_EXPORT vaml::vulkan::quad::Mat4
compose_world_mat4(const vaml::Matrix2D& transform, float offsetX, float offsetY) noexcept;

// The column-major 4x4 matrix product `c = a * b` (`v' = a*(b*v)`). Pure +
// headless — the seam the composite uses to fold the world matrix into the
// projection (`mvp = ui_projection * world`).
VAML_PRESENTATION_EXPORT vaml::vulkan::quad::Mat4
mat4_multiply(const vaml::vulkan::quad::Mat4& a, const vaml::vulkan::quad::Mat4& b) noexcept;

// One source layer to composite into a destination layer (the per-visual
// composition-node layer allocation, Stage 3.2). It is the node-property set
// `composite_node_from` consumes, but expressed as one entry so a destination
// layer can be built from a LIST of sources in a SINGLE render pass (clear once,
// draw each source as a textured quad, transparent source-over on top of the
// previous one — the content-behind-children stacking the `composite_tree`
// reference composites). `source` must be a shader-readable layer (same
// loader+device+size as the destination). `transform`/`offset` place the source's
// local pixel space into the destination's space (WPF SetTransform then SetOffset);
// `alpha` is the group alpha applied ONCE to the flattened source (SetAlpha);
// `clip` is the hard region scissor (SetClip / SetScrollableAreaClip) in the
// destination's logical coords.
struct LayerCompositeInput
{
    RenderTarget* source = nullptr;                       // shader-readable layer to sample
    vaml::Matrix2D transform = vaml::Matrix2D::identity(); // SetTransform (local -> dest)
    float offsetX = 0.0f, offsetY = 0.0f;                 // SetOffset (parent-space, AFTER transform)
    float alpha = 1.0f;                                   // SetAlpha (group alpha, applied once)
    ClipRect clip{};                                      // SetClip∩SetScrollableAreaClip (inactive = full)
};

} // namespace Impl

// ---------------------------------------------------------------------------
// The offscreen render host (RAII; move-only)
// ---------------------------------------------------------------------------

// Options for the LIVE create() path (the device-gated offscreen integration). The
// borrowed loader/device must outlive the returned host. `sceneSpec` supplies the
// SAME pipelines/layout/set-layout/atlas the window uses (the zero-drift pairing);
// its handles must outlive the host.
struct RenderTargetOptions
{
    const vaml::vulkan::VulkanLoader* loader = nullptr;  // borrowed; must outlive
    const vaml::vulkan::Device*       device = nullptr;  // borrowed; must outlive
    // The SAME scene spec the window's retained SceneRenderer uses (the S206/S210
    // Spec: the three kind pipelines + shared layout/set layout + atlas). RenderTarget
    // BORROWS these handles; it never re-authors a pipeline (zero drift).
    vaml::vulkan::ui::UiScene::Spec sceneSpec{};
    // The LOGICAL frame size the producer arranges + records at. May be UPDATED via
    // resize(); a resize WITHIN bufferCap capacity REUSES the single offscreen
    // image (no churn) — only an exceed-capacity resize grows it once.
    std::uint32_t logicalW = 0;
    std::uint32_t logicalH = 0;
    // The OVERSIZED offscreen buffer capacity (the driver's external oversubscribed
    // RESIZE-BUFFER model): the single VkImage is sized to (bufferCapW x bufferCapH)
    // so any logical size within it reuses the buffer. Defaults to the initial
    // logical size (an exact-fit single buffer).
    std::uint32_t bufferCapW = 0;
    std::uint32_t bufferCapH = 0;
    // The driver's "external-app callback, not a repo file": fired when a resize
    // would EXCEED capacity and the single offscreen image must GROW once. The
    // external app uses it to re-size its (oversized) CPU ImageBuffer if desired.
    // No-op (empty) by default. NOT a repo file — a callable the app supplies.
    std::function<void(std::uint32_t newLogicalW, std::uint32_t newLogicalH)> on_resize{};
};

// The S640a offscreen render host: renders the RETAINED scene (the producer path
// mirrors VamlRenderer: set_root/set_frame_size/set_visual_of/invalidate) to an
// OFFSCREEN image via the SAME scene pipeline, then copy_image_to_buffer -> a CPU
// ImageBuffer. The app uses the UI-thread surface (set_root/set_frame_size/
// set_visual_of/invalidate) + the render surface (render_to), mirroring the
// VamlRenderer split.
class VAML_PRESENTATION_EXPORT RenderTarget
{
public:
    // The LIVE offscreen owner: builds + owns the oversized offscreen
    // image/memory/view + the compatible color-only render pass + framebuffer + the
    // command pool/buffer + the host-visible staging buffer + a RETAINED SceneRenderer
    // over the SAME scene spec. Returns nullptr (no throw) if the SRGB guard fails or
    // any owner cannot be built. The borrowed loader/device + the sceneSpec handles
    // must outlive.
    [[nodiscard]] static std::unique_ptr<RenderTarget>
    create(const RenderTargetOptions& opts);

    ~RenderTarget();
    RenderTarget(RenderTarget&&) noexcept;
    RenderTarget& operator=(RenderTarget&&) noexcept;
    RenderTarget(const RenderTarget&)            = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    // ----------------------- UI-thread surface (S212 producer path) ---------
    // Attaches the core visual tree root (BORROWED — the app owns it; must outlive
    // this host while in use). Mirrors VamlRenderer::set_root. Returns false if null.
    [[nodiscard]] bool set_root(vaml::UIElement* root) noexcept;
    // The arrange/frame size (logical px) — mirrors VamlRenderer::set_frame_size.
    void set_frame_size(std::uint32_t width, std::uint32_t height) noexcept;
    // The visualOf material seam (default_visual_of() unless overridden) — mirrors
    // VamlRenderer::set_visual_of.
    void set_visual_of(std::function<vaml::vulkan::ui::ElementVisual(const vaml::UIElement&)> visualOf);
    // The S212 producer step: Measure + Arrange the attached tree at the logical
    // frame size, encode via visualOf into the S206 draw list, then set_scene into
    // the RETAINED SceneRenderer (the EncodeIfDirty pulse for the next render_to).
    // Returns false when nothing was encoded (no root/frame size).
    bool invalidate();

    // ------------------------- render surface --------------------------------
    // The HEADLINE: render_to records the RETAINED scene against the offscreen
    // target, copy_image_to_buffer -> the CPU `out` ImageBuffer (the ACTUAL
    // GPU-emitted BGRA bytes). Honors image_buffer_ensure_capacity (the external-app
    // RESIZE-BUFFER: reuse an oversized out, only grow when it must). Returns false
    // on failure (no device-live owner / no root / a record/copy failure). On
    // success `out` holds width*height*4 bytes; on failure `out` is untouched/a
    // zero-size buffer.
    bool render_to(Impl::ImageBuffer& out);
    // Convenience: allocates + returns a fresh ImageBuffer on success (nullopt on
    // failure).
    [[nodiscard]] std::optional<Impl::ImageBuffer> render();

    // A resize REQUEST (logical size). Applies the RESIZE-BUFFER policy: within
    // capacity -> reuse the single offscreen image (recompute extent + copy region,
    // NO churn); exceed capacity -> grow the image ONCE + fire the on_resize callback.
    void resize(std::uint32_t width, std::uint32_t height);

    // State accessors (headless-observable).
    [[nodiscard]] bool has_root() const noexcept { return root_ != nullptr; }
    [[nodiscard]] std::uint32_t logical_width()  const noexcept { return logicalW_; }
    [[nodiscard]] std::uint32_t logical_height() const noexcept { return logicalH_; }
    [[nodiscard]] std::uint32_t buffer_cap_width()  const noexcept { return bufferCapW_; }
    [[nodiscard]] std::uint32_t buffer_cap_height() const noexcept { return bufferCapH_; }
    [[nodiscard]] float last_framebuffer_scale() const noexcept { return lastScale_; }
    [[nodiscard]] bool dirty() const noexcept { return dirty_; }

    // ------------------- S1591 (Stage 3.1) — samplable layer surface ---------
    // The offscreen image is a SAMPLABLE LAYER TARGET (created with
    // VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | TRANSFER_SRC_BIT | SAMPLED_BIT and
    // paired with a clamp/linear sampler). A parent offscreen composite pass
    // (S482/S483, G-live) binds (layer_image_view, layer_sampler) as a sampled
    // texture to chain this rendered sub-tree into the composite. Returns
    // VK_NULL_HANDLE before create() succeeds / on a headless (no-device) host.
    [[nodiscard]] VkImage            layer_image()      const noexcept;
    [[nodiscard]] VkImageView        layer_image_view() const noexcept;
    [[nodiscard]] VkSampler          layer_sampler()    const noexcept;
    [[nodiscard]] VkImageUsageFlags  layer_image_usage() const noexcept;
    // True iff the layer is a real, samplable target: an image + view + sampler
    // exist AND the image was created with VK_IMAGE_USAGE_SAMPLED_BIT. The device
    // test asserts this on hardware (the substrate the live group composite needs).
    [[nodiscard]] bool               is_samplable() const noexcept;

    // S1591 (Stage 3.3 substrate) — turn the rendered layer into a SHADER-READABLE
    // layer: record + submit ONE image-layout barrier moving the offscreen image to
    // VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL (framebuffer/transfer writes visible to
    // the fragment stage). A parent composite pass (S482/S483, G-live) can then bind
    // it through `layer_descriptor()`. Call AFTER render()/render_to has produced the
    // layer. Returns false on a headless (no-device) host / a barrier failure; a
    // subsequent render()/render_to re-renders the layer (resetting the sample-ready
    // state). The transition is the exact `CompositionNode` sub-tree → texture hand-off
    // the group composite consumes.
    bool make_layer_samplable();

    // The VkDescriptorImageInfo the composite pass feeds to its combined-image-sampler
    // binding: { layer_sampler, layer_image_view, SHADER_READ_ONLY_OPTIMAL }. Valid
    // after create(); most meaningful after make_layer_samplable().
    [[nodiscard]] VkDescriptorImageInfo layer_descriptor() const noexcept;

    // True iff make_layer_samplable() has transitioned the layer for sampling (and no
    // re-render has since reset it).
    [[nodiscard]] bool               is_layer_sample_ready() const noexcept { return layerSampleReady_; }

    // ------------------- S1591 (Stage 3.3 / G-live) — COMPOSITE the layer -----
    // The real flatten→sample→group-alpha step a CompositionNode group performs:
    // draws ONE fullscreen quad into THIS offscreen target that SAMPLES `source`'s
    // shader-readable layer (source.make_layer_samplable() is called first) via the
    // proven S200 quad pipeline (set-0-binding-0 combined image sampler), multiplies
    // it by `opacity` (the group alpha) and straight-alpha blends it over
    // `clearColor` (defaults to transparent black). The source sub-tree is therefore
    // FLATTENED into `source`'s layer ONCE, then composited as a unit — the group
    // semantic that a per-primitive opacity fold CANNOT reproduce. Returns the
    // composited ImageBuffer (the ACTUAL GPU-emitted BGRA bytes), or nullopt on a
    // headless/no-device host or a record/copy failure. `source` and `this` must be
    // built on the SAME loader+device (the shared queue serialises the two submits).
    [[nodiscard]] std::optional<Impl::ImageBuffer>
    composite_from(RenderTarget& source, float opacity = 1.0f,
                   const float clearColor[4] = nullptr);

    // S1591 (Stage 3.3 remainder / G-live) — composite `source`'s shader-readable
    // layer onto THIS target honoring a WPF `CompositeNode`'s NODE PROPERTIES, so a
    // node's whole flattened sub-tree is placed exactly as the reference
    // `composite_tree` composites it (not just the opaque-layer + group-alpha case
    // `composite_from` proves):
    //   * `node.alpha`     -> the group alpha applied ONCE (SetAlpha)  [same math as
    //                         composite_from's `opacity`];
    //   * `node.transform` -> the layer is placed under the node's 2D affine
    //                         (CompositionNode.SetTransform) — folded into the
    //                         composite quad's model via `compose_world_mat4`;
    //   * `node.offset`    -> the parent-space translation applied AFTER the
    //                         transform (SetOffset, WPF TransformToOuterSpace);
    //   * `node.clip` + `node.scrollClip` -> the node's hard region scissor over the
    //                         flattened sub-tree (SetClip / SetScrollableAreaClip),
    //                         intersected and mapped to the framebuffer by
    //                         `clip_rect_to_scissor`. (`clipShape==1` elliptical
    //                         clips stay an AABB scissor here — the analytic ellipse
    //                         coverage is the primitive-path item 1.5.)
    // The `source` layer content is in the node's LOCAL pixel space; the transform
    // + offset reconstruct its world placement, exactly like `build_composition_tree`
    // localizes a node's items and lets the node carry the placement. Returns the
    // composited ImageBuffer, or nullopt on a headless/no-device host or a
    // record/copy failure. `source` and `this` must share the loader+device.
    [[nodiscard]] std::optional<Impl::ImageBuffer>
    composite_node_from(RenderTarget& source, const vaml::vulkan::ui::CompositeNode& node,
                        const float clearColor[4] = nullptr);

    // ------------------- S1591 (Stage 3.2 / G-live) — PER-VISUAL LAYERS ------
    // Feed an explicit DrawItem list to the retained SceneRenderer (bypassing the
    // root/visualOf path) so a composition node's OWN content — already a LOCAL
    // DrawItem vector produced by `build_composition_tree` — can be rendered into
    // its private offscreen layer WITHOUT a UIElement round-trip. Set once, then
    // `render_layer()` rasterizes it. Returns false with no live SceneRenderer.
    bool set_items(std::vector<vaml::vulkan::ui::DrawItem> items);

    // Rasterize the retained scene (from set_items / invalidate) into THIS offscreen
    // image, then transition it to SHADER_READ_ONLY_OPTIMAL — a SAMPLE-READY layer
    // with NO CPU readback (the per-visual layer the parent composite consumes).
    // Returns false on a headless host / no retained scene.
    bool render_layer();

    // Composite a LIST of source layers into THIS target in ONE render pass: clear
    // to `clearColor` (default transparent), then for each entry bind its layer as
    // the sampled texture, place it by transform+offset (folded into the quad MVP),
    // scissor it by its clip, apply its alpha ONCE as the quad's vertex alpha, and
    // draw it transparent-source-over on what is already there (content-behind-
    // children stacking). Leaves THIS image SAMPLE-READY (no readback). This is the
    // single recording authority the nested per-visual layer builder uses per node.
    // Returns false on a headless host / a null/oversized source list / a record or
    // submit failure.
    bool composite_many(const std::vector<Impl::LayerCompositeInput>& inputs,
                        const float clearColor[4] = nullptr);

    // Copy THIS (sample-ready or recently rendered) layer image back to a CPU
    // ImageBuffer. Transitions the image to TRANSFER_SRC first. Returns false on a
    // headless host / a copy failure.
    bool read_layer(Impl::ImageBuffer& out);

    // S1591 (Stage 3.2 / G-live) — the RECURSIVE per-visual layer allocation: walk
    // the WPF `CompositeNode` tree (built by `build_composition_tree`) and, for
    // every node, allocate a private offscreen layer, render the node's OWN items
    // into it (local alpha, local space), then composite each CHILD subtree ON TOP
    // (child transform/offset/clip/alpha) in a single pass — content-behind-
    // children — and finally apply the root's node properties as the whole tree is
    // composited onto THIS target. This reproduces `composite_tree`'s math on the
    // GPU: every node boundary is a real layer composite, NOT a per-primitive fold;
    // a nested group therefore composites group-over-group (the overlap double-
    // darkening of the per-primitive model CANNOT occur). Returns the composited
    // ImageBuffer, or nullopt on a headless host / a spawn/composite failure. THIS
    // target is the destination (its logical size sets the frame). `source`/children
    // layers are spawned from the same loader+device+sceneSpec.
    [[nodiscard]] std::optional<Impl::ImageBuffer>
    composite_tree_from(const vaml::vulkan::ui::CompositeNode& root,
                        const float clearColor[4] = nullptr);

    // ------------------- S1591 (Stage 3.5) — WINDOW-present substrate --------
    // Composite the composition-node TREE onto THIS offscreen image via the SAME
    // per-visual layer math as `composite_tree_from`, but WITHOUT the CPU readback:
    // the image is left in SHADER_READ_ONLY_OPTIMAL + sample-ready, ready to be
    // BLITTED to the window swapchain (`blit_layer`). This is the GPU→GPU form of
    // the group composite the WINDOW-present path adopts (Stage 3.5) so the live
    // viewer no longer folds opacity per-primitive (`UiSceneEncoder`/
    // `DrawingContextVk` fold sites are deleted at 3.4). The `root` is the
    // immutable `CompositeNode` snapshot the caller built on its OWN thread
    // (`build_composition_tree`) — this call does NO tree walk of a live UIElement,
    // so it is safe to run on the render thread against a UI-thread-built snapshot
    // (the marshalling contract; no data race). Returns false on a headless host /
    // a spawn/composite failure.
    bool composite_tree_to_layer(const vaml::vulkan::ui::CompositeNode& root,
                                 const float clearColor[4] = nullptr);

    // Blit THIS target's sample-ready layer as a fullscreen textured quad into the
    // CURRENTLY-ACTIVE render pass on `cmd` (the window swapchain pass the caller
    // began). A pipeline is built (lazily, cached per `renderPass`) for
    // (`renderPass`,`colorFormat`,`sampleCount`,`hasDepth`). The quad spans
    // `logicalW`×`logicalH` px sampling the layer at UV 0..1, premultiplied-source-
    // over at group alpha `alpha`, positioned by `mvp` (= ui_projection(logicalW,
    // logicalH) · view). The viewport/scissor is set to the PHYSICAL `viewportExtent`,
    // so the logical composite is NDC-mapped to fill the physical framebuffer (the
    // DPI scale is the NDC→viewport mapping — 1 logical px renders at
    // `viewportExtent/logical` physical px, crisp for integer DPI). Does NOT
    // begin/end the render pass (the caller owns the presenter's acquired frame).
    // Returns false on a headless host / a not-sample-ready layer / a pipeline build
    // failure.
    bool blit_layer(VkCommandBuffer cmd, VkRenderPass renderPass, VkFormat colorFormat,
                    float logicalW, float logicalH, const VkExtent2D& viewportExtent,
                    bool hasDepth, VkSampleCountFlagBits samples,
                    const vaml::vulkan::quad::Mat4& mvp, float alpha = 1.0f);

    // S1591 (Stage 3.5) - DEVICE SELF-CHECK ("write twice, diff"). Composites `root`
    // into a SPAWNED source layer (composite_tree_to_layer), then BLITS that layer
    // into THIS target's own offscreen render pass via the EXACT window-present blit
    // (blit_layer). Leaves THIS image = the blit result, so a caller can read_layer()
    // it and diff it against composite_tree_from(root): on-HARDWARE proof that the
    // present blit equals the offscreen group composite - no live window required.
    // Returns false on a headless host / a spawn or composite/blit failure.
    bool blit_selfcheck(const vaml::vulkan::ui::CompositeNode& root,
                        const float* clearColor = nullptr);

private:
    RenderTarget();

    // The CPU/merge state (the S212 producer surface).
    vaml::UIElement* root_ = nullptr;  // BORROWED; app-owned
    std::uint32_t logicalW_ = 0;
    std::uint32_t logicalH_ = 0;
    std::uint32_t bufferCapW_ = 0;
    std::uint32_t bufferCapH_ = 0;
    std::function<vaml::vulkan::ui::ElementVisual(const vaml::UIElement&)> visualOf_;
    bool dirty_ = false;
    // S1591 (Stage 3.3 substrate): true after make_layer_samplable() has moved the
    // layer to SHADER_READ_ONLY_OPTIMAL; cleared by a re-render (render/render_to).
    bool layerSampleReady_ = false;
    float lastScale_ = 1.0f;
    // The on-resize callback slot (the driver's external-app callback).
    std::function<void(std::uint32_t, std::uint32_t)> onResize_;
    // The creation context (loader/device/sceneSpec) — retained so `composite_tree_
    // from` can SPAWN the per-visual layers from the same device + scene pipelines.
    RenderTargetOptions ctx_{};
    // True once set_items() has fed an explicit DrawItem list (render_layer source).
    bool hasItems_ = false;
    // S1591 (Stage 3.2→3.4) — the faithful WPF composition-node TREE built by
    // invalidate() from the attached root (`build_composition_tree`). When present,
    // render_to() composites it via `composite_tree_from` — the per-visual group
    // composite (each Visual's alpha/transform/clip applied ONCE to its whole
    // flattened sub-tree) — as the SOLE runtime authority of the offscreen sink,
    // NOT the flat per-primitive encode. This is the "reference `composite_tree`
    // becomes the real sink" adoption: the offscreen authoritative render (S640a/
    // S641) is the group composite, so a translucent overlapping group no longer
    // double-darkens. (The window present path keeps the flat per-primitive interim
    // until it adopts the same offscreen composite — session-context named step.)
    std::optional<vaml::vulkan::ui::CompositeNode> tree_;

    // The live composition state (null until create() succeeds).
    std::unique_ptr<vaml::vulkan::ui::SceneRenderer> sceneRenderer_;
    VkRenderPass    renderPass_   = VK_NULL_HANDLE;  // offscreen (owned)
    struct DeviceOwner;                              // the offscreen RAII resources
    std::unique_ptr<DeviceOwner> dev_;               // offscreen image/view/memory/framebuffer/command/staging
    // S1591 (Stage 3.3 / G-live) — the lazy composite-pass resources (quad pipeline
    // over THIS target's render pass + its descriptor set + the fullscreen quad VBO).
    // Built on the first composite_from() call; rebuilt if the render pass changes.
    struct CompositeOwner;
    std::unique_ptr<CompositeOwner> comp_;
    // S1591 (Stage 3.5) — the WINDOW-present blit resources: a QuadPipeline built
    // over the EXTERNAL swapchain render pass (colorFormat/sampleCount/hasDepth may
    // differ from the offscreen pass) + its descriptor pool. Built lazily by
    // blit_layer(), cached per (renderPass) and rebuilt if the swapchain pass changes.
    struct PresentOwner;
    std::unique_ptr<PresentOwner> present_;

    // Build (or rebuild) the present blit pipeline for the given external render
    // pass + format + sample count + depth presence. Returns true on success.
    bool ensure_present_pass(VkRenderPass renderPass, VkFormat colorFormat,
                             bool hasDepth, VkSampleCountFlagBits samples);

    // The SINGLE-source composite with CPU readback (composite_from / composite_node_from):
    // draw `source`'s shader-readable layer as one quad through `mvp`, scissored by
    // `scissor`, at vertex-alpha `opacity`, over `clearColor`, then copy back.
    [[nodiscard]] std::optional<Impl::ImageBuffer>
    record_composite(RenderTarget& source, const vaml::vulkan::quad::Mat4& mvp,
                     const VkRect2D& scissor, float opacity, const float* clearColor);

    // Build (or rebuild, if the render pass changed) the lazy composite-pass
    // resources (quad pipeline + a descriptor pool sized for many source layers + a
    // persistent multi-quad VBO). Shared by every composite entry point.
    bool ensure_composite_pass();

    // The single recording authority: clear THIS image, draw each source layer as a
    // textured quad (transform+offset folded into the MVP, clip as scissor, alpha as
    // vertex alpha) transparent-source-over, then transition to SHADER_READ_ONLY —
    // sample-ready, NO readback. (`composite_many` = this; the readback entry points
    // = this + `read_layer`.)
    bool composite_inputs_to_layer(const std::vector<Impl::LayerCompositeInput>& inputs,
                                   const float* clearColor);

    // composite_inputs_to_layer + read_layer convenience (the flatten→sample→alpha
    // readback form the single-source entry points and the tree root use).
    [[nodiscard]] std::optional<Impl::ImageBuffer>
    composite_inputs(const std::vector<Impl::LayerCompositeInput>& inputs, const float* clearColor);

    // Spawn a fresh offscreen layer (same loader/device/sceneSpec + size as THIS
    // target) — the per-visual layer the recursive builder allocates per node.
    [[nodiscard]] std::unique_ptr<RenderTarget> spawn_layer();

    // Recursively build the private layer for one composition node (own items →
    // layer, each child subtree → layer composited on top). Returns the sample-ready
    // node layer WITHOUT this node's OWN alpha applied (the PARENT applies it, so a
    // node's alpha fades its whole flattened sub-tree exactly once).
    [[nodiscard]] std::unique_ptr<RenderTarget>
    build_composition_layer(const vaml::vulkan::ui::CompositeNode& node);
};

} // namespace vaml::presentation
