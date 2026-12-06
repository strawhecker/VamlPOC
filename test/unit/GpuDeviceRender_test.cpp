// S1591 - GPU/BACKGROUND lane (RAIL 2) DEVICE test (vaml-gpu-tests).
// Drives the PHYSICAL GPU: headless Vulkan device, UiScene Solid/Sdf/Border
// pipelines + texture atlas, RenderTarget (offscreen), render() -> ImageBuffer,
// asserts ACTUAL GPU pixels. Stage 1 (D-live): ellipse/triangle/line/rounded are
// TRUE shapes (triangle+line via true per-vertex geometry; ellipse+rounded via the
// shape-aware solid fragment) - each asserts an INKED interior point + a CLEAR
// point inside the AABB but outside the shape (the AABB-fill gap now CLOSED).
// ORIENTATION: offscreen fb is Vulkan y-down -> logical (lx,ly) is framebuffer row
// (H-1-ly). lpx() maps logical->bytes.
#include "doctest/doctest.h"

#include <vaml/vulkan/VulkanLoader.h>
#include <vaml/vulkan/VulkanInstance.h>
#include <vaml/vulkan/gpu/BestGpuSelection.h>
#include <vaml/vulkan/QueueFamilySelection.h>
#include <vaml/vulkan/Device.h>
#include <vaml/vulkan/RenderPass.h>
#include <vaml/vulkan/ShaderModule.h>
#include <vaml/vulkan/ui/UiPipeline.h>
#include <vaml/vulkan/ui/UiScene.h>
#include <vaml/vulkan/ui/GroupComposite.h>
#include <vaml/vulkan/quad/TextureAtlas.h>
#include <vaml/presentation/RenderTarget.h>
#include <vaml/core/UIElement.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

using namespace vaml;
using namespace vaml::vulkan;

namespace {

struct Stack
{
    VulkanLoader loader;
    std::unique_ptr<VulkanInstance> instance;
    std::unique_ptr<Device>         device;
    std::unique_ptr<RenderPass>     renderPass;
    std::unique_ptr<ShaderModule>   uiVert, sdfFrag, solidFrag, borderFrag;
    std::unique_ptr<ui::UiPipeline> solidPipe, sdfPipe, borderPipe;
    std::unique_ptr<quad::TextureAtlas> atlas;

    bool build()
    {
        VulkanInstance::Config icfg;
        icfg.enableValidation = false;
        instance = VulkanInstance::create(loader, icfg);
        if (!instance)
            return false;
        auto best = gpu::select_best_gpu(loader, *instance, nullptr, gpu::preferred_gpu_env_name());
        if (!best)
            return false;
        const PhysicalDeviceInfo& phys = best->best;

        std::uint32_t famCount = 0;
        loader.vkGetPhysicalDeviceQueueFamilyProperties(phys.device, &famCount, nullptr);
        if (famCount == 0)
            return false;
        std::vector<VkQueueFamilyProperties> fams(famCount);
        loader.vkGetPhysicalDeviceQueueFamilyProperties(phys.device, &famCount, fams.data());
        auto fam = select_queue_family(fams.data(), famCount,
                                       [](std::uint32_t) { return true; });
        if (!fam)
            return false;

        Device::Config cfg(1.0f);
        cfg.enableSwapchain = false;
        device = Device::create(loader, phys, *fam, cfg);
        if (!device)
            return false;

        const VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB;
        renderPass = RenderPass::create(loader, *device, colorFormat, std::nullopt,
                                        VK_SAMPLE_COUNT_1_BIT);
        if (!renderPass)
            return false;

        uiVert    = ShaderModule::create(loader, *device, ui_vertex_spirv());
        sdfFrag   = ShaderModule::create(loader, *device, sdf_text_fragment_spirv());
        solidFrag = ShaderModule::create(loader, *device, solid_color_fragment_spirv());
        borderFrag= ShaderModule::create(loader, *device, border_fragment_spirv());
        if (!uiVert || !sdfFrag || !solidFrag || !borderFrag)
            return false;

        ui::UiPipelineSpec ps;
        ps.renderPass   = renderPass->render_pass();
        ps.colorFormat  = colorFormat;
        ps.hasDepth     = false;
        ps.sampleCount  = VK_SAMPLE_COUNT_1_BIT;
        ps.extent       = { 32u, 32u };
        ps.vertexModule = uiVert->shader_module();

        ps.fragmentModule = solidFrag->shader_module();
        solidPipe = ui::UiPipeline::create(loader, *device, ps, ui::UiShaderKind::Solid);
        if (!solidPipe) return false;
        ps.fragmentModule = sdfFrag->shader_module();
        sdfPipe = ui::UiPipeline::create(loader, *device, ps, ui::UiShaderKind::SdfText);
        if (!sdfPipe) return false;
        ps.fragmentModule = borderFrag->shader_module();
        borderPipe = ui::UiPipeline::create(loader, *device, ps, ui::UiShaderKind::Border);
        if (!borderPipe) return false;

        atlas = quad::TextureAtlas::create(loader, *device, 4096u, 2048u, 16u, 8u);
        if (!atlas) return false;
        return true;
    }

    ui::UiScene::Spec scene_spec() const
    {
        ui::UiScene::Spec s;
        s.renderPass     = renderPass->render_pass();
        s.colorFormat    = VK_FORMAT_B8G8R8A8_SRGB;
        s.extent         = { 32u, 32u };
        s.pipelineLayout = solidPipe->pipeline_layout();
        s.setLayout      = solidPipe->descriptor_set_layout();
        s.sdfPipeline    = sdfPipe->pipeline();
        s.solidPipeline  = solidPipe->pipeline();
        s.borderPipeline = borderPipe->pipeline();
        s.atlasView      = atlas->image_view();
        s.atlasSampler   = atlas->sampler();
        s.inFlightCount  = 3;
        return s;
    }
};

std::optional<presentation::Impl::ImageBuffer>
render_one(Stack& s, const ui::DrawItem& item, ui::MaterialKind mat)
{
    presentation::RenderTargetOptions opts;
    opts.loader      = &s.loader;
    opts.device      = s.device.get();
    opts.sceneSpec   = s.scene_spec();
    opts.logicalW    = 32u;
    opts.logicalH    = 32u;
    opts.bufferCapW  = 32u;
    opts.bufferCapH  = 32u;

    auto rt = presentation::RenderTarget::create(opts);
    if (!rt)
        return std::nullopt;

    auto vis = [item, mat](const UIElement&) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = mat;
        ev.item = item;
        return ev;
    };

    UIElement root;
    rt->set_visual_of(vis);
    if (!rt->set_root(&root))
        return std::nullopt;
    rt->set_frame_size(32u, 32u);
    if (!rt->invalidate())
        return std::nullopt;
    return rt->render();
}

struct RGBA { int r, g, b, a; };

RGBA lpx(const presentation::Impl::ImageBuffer& img, int lx, int ly)
{
    const int fy = static_cast<int>(img.height) - 1 - ly;
    const std::size_t i = (static_cast<std::size_t>(fy) * img.width + static_cast<std::size_t>(lx)) * 4u;
    return { static_cast<int>(img.bgra[i + 2]), static_cast<int>(img.bgra[i + 1]),
             static_cast<int>(img.bgra[i + 0]), static_cast<int>(img.bgra[i + 3]) };
}

bool inked(const RGBA& p) { return p.a > 200; }
bool clear(const RGBA& p) { return p.a < 40; }

} // namespace

TEST_CASE("S1591 GPU: solid fill + border ring render on the device")
{
    Stack s;
    REQUIRE(s.build());

    {
        auto img = render_one(s, ui::solid_rect(0, 0, 32, 32, ui::Color4{1, 0, 0, 1}),
                              ui::MaterialKind::Solid);
        REQUIRE(img.has_value());
        const RGBA c = lpx(*img, 16, 16);
        CHECK(inked(c));
        CHECK(c.r > 200);
        CHECK(c.g < 60);
    }
    {
        auto img = render_one(s, ui::border_rect(0, 0, 32, 32, ui::Color4{0, 0, 0, 1},
                                                 0.125f, 0.0f, 0.0f),
                              ui::MaterialKind::Border);
        REQUIRE(img.has_value());
        CHECK(inked(lpx(*img, 1, 16)));
        CHECK(clear(lpx(*img, 16, 16)));
    }
}

TEST_CASE("S1591 Stage 1: ellipse renders a TRUE ellipse, not its AABB")
{
    Stack s;
    REQUIRE(s.build());
    auto img = render_one(s, ui::ellipse_item(16, 16, 12, 12, ui::Color4{1, 0, 0, 1}),
                          ui::MaterialKind::Solid);
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 16)));
    CHECK(clear(lpx(*img, 5, 5)));
    CHECK(clear(lpx(*img, 27, 5)));
}

TEST_CASE("S1591 Stage 1: triangle renders a TRUE triangle, not its AABB")
{
    Stack s;
    REQUIRE(s.build());
    auto img = render_one(s, ui::triangle_item(16, 4, 28, 28, 4, 28, ui::Color4{0, 1, 0, 1}),
                          ui::MaterialKind::Solid);
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 22)));
    CHECK(clear(lpx(*img, 5, 5)));
    CHECK(clear(lpx(*img, 27, 5)));
}

TEST_CASE("S1591 Stage 1: line renders a TRUE capsule, not its AABB")
{
    Stack s;
    REQUIRE(s.build());
    auto img = render_one(s, ui::line_item(6, 6, 26, 26, 2, ui::Color4{0, 0, 1, 1}),
                          ui::MaterialKind::Solid);
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 16)));
    CHECK(clear(lpx(*img, 6, 24)));
    CHECK(clear(lpx(*img, 24, 6)));
}

TEST_CASE("S1591 Stage 1: rounded-rect renders a TRUE rounded fill, not its AABB")
{
    Stack s;
    REQUIRE(s.build());
    auto img = render_one(s, ui::rounded_rect_item(4, 4, 24, 24, 0.5f, ui::Color4{1, 0, 0, 1}),
                          ui::MaterialKind::Solid);
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 16)));
    CHECK(clear(lpx(*img, 5, 5)));
    CHECK(clear(lpx(*img, 27, 27)));
}

TEST_CASE("S1591 item 1.5: elliptical CLIP-region masks a fill to the true region")
{
    Stack s;
    REQUIRE(s.build());
    ui::DrawItem it = ui::solid_rect(0, 0, 32, 32, ui::Color4{1, 0, 0, 1});
    it.clipActive = true;
    it.clipShape  = 1;                       // EllipseGeometry clip region
    it.clipX = 0.0f; it.clipY = 0.0f;
    it.clipW = 32.0f; it.clipH = 32.0f;
    auto img = render_one(s, it, ui::MaterialKind::Solid);
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 16)));         // center: inside the inscribed ellipse
    CHECK(clear(lpx(*img, 2, 2)));           // corner: inside AABB, OUTSIDE ellipse
    CHECK(clear(lpx(*img, 29, 29)));
}

// S1591 (Stage 3.1) — the offscreen target is a SAMPLABLE LAYER TARGET: the
// image is created with VK_IMAGE_USAGE_SAMPLED_BIT and paired with a real
// sampler, so a parent offscreen composite pass (S482/S483, G-live) can bind
// (layer_image_view, layer_sampler) as a texture and chain this rendered
// sub-tree into the composite. This is the substrate the live group composite
// needs; it renders REAL GPU pixels into the layer, then proves the layer is
// samplable (image + view + sampler + SAMPLED usage) — asserted on hardware.
TEST_CASE("S1591 Stage 3.1: offscreen target is a SAMPLABLE layer (image+SAMPLED+sampler)")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    auto rt = presentation::RenderTarget::create(opts);
    REQUIRE(rt);

    // The substrate property: a real, samplable offscreen layer.
    CHECK(rt->is_samplable());
    CHECK(rt->layer_image()      != VK_NULL_HANDLE);
    CHECK(rt->layer_image_view() != VK_NULL_HANDLE);
    CHECK(rt->layer_sampler()    != VK_NULL_HANDLE);
    CHECK((rt->layer_image_usage() & VK_IMAGE_USAGE_SAMPLED_BIT) != 0u);
    CHECK((rt->layer_image_usage() & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) != 0u);

    // And it is still a LIVE render target: render a solid fill into the layer at
    // LOCAL alpha (the SAMPLED usage addition must not change the rendered pixels).
    UIElement root;
    rt->set_visual_of([](const UIElement&) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = ui::MaterialKind::Solid;
        ev.item = ui::solid_rect(0, 0, 32, 32, ui::Color4{0, 1, 0, 1});
        return ev;
    });
    REQUIRE(rt->set_root(&root));
    rt->set_frame_size(32u, 32u);
    REQUIRE(rt->invalidate());
    auto img = rt->render();
    REQUIRE(img.has_value());
    const RGBA c = lpx(*img, 16, 16);
    CHECK(inked(c));
    CHECK(c.g > 200);       // the fill color survives on the samplable layer
    CHECK(c.r < 60);
}

// S1591 (Stage 3.3 substrate) — the rendered LAYER becomes SHADER-READABLE so a
// parent composite pass (S482/S483, G-live) can SAMPLE it. After render() the
// layer sits in TRANSFER_SRC (the readback copy); make_layer_samplable() records +
// submits the exact image-layout barrier to SHADER_READ_ONLY_OPTIMAL, and
// layer_descriptor() yields the {sampler, image_view, SHADER_READ_ONLY_OPTIMAL}
// the composite pass feeds to its combined-image-sampler binding. Asserted on
// hardware: the transition executes and the descriptor references the real layer.
TEST_CASE("S1591 Stage 3.3 substrate: the layer becomes SHADER-READ ready (transition + descriptor)")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    auto rt = presentation::RenderTarget::create(opts);
    REQUIRE(rt);
    REQUIRE(rt->is_samplable());

    // Render a solid fill into the layer first (the layer must hold real pixels
    // before it becomes a composite source).
    UIElement root;
    rt->set_visual_of([](const UIElement&) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = ui::MaterialKind::Solid;
        ev.item = ui::solid_rect(0, 0, 32, 32, ui::Color4{0, 0, 1, 1});
        return ev;
    });
    REQUIRE(rt->set_root(&root));
    rt->set_frame_size(32u, 32u);
    REQUIRE(rt->invalidate());
    auto img = rt->render();
    REQUIRE(img.has_value());
    CHECK(inked(lpx(*img, 16, 16)));

    // After render_to the layer is TRANSFER_SRC (not yet sample-ready).
    CHECK_FALSE(rt->is_layer_sample_ready());

    // The transition to SHADER_READ_ONLY_OPTIMAL executes on the device.
    CHECK(rt->make_layer_samplable());
    CHECK(rt->is_layer_sample_ready());

    // The composite-facing descriptor references the REAL layer surface.
    const VkDescriptorImageInfo di = rt->layer_descriptor();
    CHECK(di.sampler     == rt->layer_sampler());
    CHECK(di.imageView   == rt->layer_image_view());
    CHECK(di.imageLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    CHECK(di.sampler   != VK_NULL_HANDLE);
    CHECK(di.imageView != VK_NULL_HANDLE);

    // Idempotent: a second call is a safe no-op (already sample-ready).
    CHECK(rt->make_layer_samplable());
    CHECK(rt->is_layer_sample_ready());
}

// S1591 (Stage 3.3 / G-live) — the COMPOSITE: a source sub-tree is FLATTENED into
// its offscreen layer ONCE (opaque blue fill), then SAMPLED by a fullscreen quad
// through the S200 quad pipeline into a destination offscreen target with the group
// alpha (0.5) and straight-alpha blended over an opaque-black clear. On the device
// this must yield ~50%-strength blue (the group-alpha applied ONCE to the flattened
// layer) — the real flatten→sample→group-alpha step a CompositionNode group owns.
TEST_CASE("S1591 Stage 3.3: composite SAMPLES the layer and applies group alpha on device")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    // --- the source layer: an OPAQUE BLUE fill, rendered (flattened) into its layer ---
    auto src = presentation::RenderTarget::create(opts);
    REQUIRE(src);
    UIElement srcRoot;
    src->set_visual_of([](const UIElement&) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = ui::MaterialKind::Solid;
        ev.item = ui::solid_rect(0, 0, 32, 32, ui::Color4{0, 0, 1, 1});
        return ev;
    });
    REQUIRE(src->set_root(&srcRoot));
    src->set_frame_size(32u, 32u);
    REQUIRE(src->invalidate());
    auto srcImg = src->render();
    REQUIRE(srcImg.has_value());
    const RGBA srcPx = lpx(*srcImg, 16, 16);
    CHECK(srcPx.b > 200);   // the layer holds full-strength blue

    // --- composite at group alpha 0.5 over an OPAQUE BLACK clear ---
    auto dst = presentation::RenderTarget::create(opts);
    REQUIRE(dst);
    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    auto half = dst->composite_from(*src, 0.5f, black);
    REQUIRE(half.has_value());
    const RGBA h = lpx(*half, 16, 16);
    CHECK(h.b > 40);        // blue survives the composite (sampled + re-encoded)
    CHECK(h.b < srcPx.b);   // ... but at ~half strength (the group alpha applied)
    CHECK(h.r < 80);
    CHECK(h.g < 80);

    // --- composite at full opacity over opaque black == the source colour ---
    auto dst2 = presentation::RenderTarget::create(opts);
    REQUIRE(dst2);
    auto full = dst2->composite_from(*src, 1.0f, black);
    REQUIRE(full.has_value());
    const RGBA f = lpx(*full, 16, 16);
    CHECK(f.b > 200);
    CHECK(f.r < 60);
    CHECK(f.g < 60);
}

// S1591 (Stage 3.3 remainder / G-live) — composite a source layer honoring a
// WPF `CompositeNode`'s NODE PROPERTIES on the device. The source is an opaque-blue
// full layer (flattened sub-tree); `composite_node_from` places it under the node's
// SetOffset (transform+offset folded into the composite quad's model) and scissors
// it to the node's SetClip region (content+children flattened then clipped as a
// unit). This is the transform/clip/offset propagation `composite_from` did not yet
// carry. Asserts ACTUAL GPU pixels:
//   * OFFSET (+16 in x): the layer shifts right -> left half stays black, right inked.
//   * CLIP (top-left quarter): only the top-left quarter survives, the rest black.
TEST_CASE("S1591 Stage 3.3: composite_node_from carries node offset + clip on device")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    // --- the source layer: an OPAQUE BLUE full fill, flattened into its layer ---
    auto src = presentation::RenderTarget::create(opts);
    REQUIRE(src);
    UIElement srcRoot;
    src->set_visual_of([](const UIElement&) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = ui::MaterialKind::Solid;
        ev.item = ui::solid_rect(0, 0, 32, 32, ui::Color4{0, 0, 1, 1});
        return ev;
    });
    REQUIRE(src->set_root(&srcRoot));
    src->set_frame_size(32u, 32u);
    REQUIRE(src->invalidate());
    REQUIRE(src->render().has_value());

    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // --- OFFSET (+16 in x): the node's SetOffset shifts the whole layer right ---
    {
        auto dst = presentation::RenderTarget::create(opts);
        REQUIRE(dst);
        ui::CompositeNode node;         // alpha 1, identity transform, no clip
        node.offsetX = 16.0f;
        node.offsetY = 0.0f;
        auto img = dst->composite_node_from(*src, node, black);
        REQUIRE(img.has_value());
        // Column x∈[16,32) is covered by the shifted layer -> blue; x∈[0,16) stays
        // the black clear.
        CHECK(lpx(*img, 24, 16).b > 200);
        CHECK(lpx(*img, 8, 16).b < 40);
    }

    // --- CLIP (top-left quarter): SetClip scissors the flattened sub-tree ---
    {
        auto dst = presentation::RenderTarget::create(opts);
        REQUIRE(dst);
        ui::CompositeNode node;         // alpha 1, identity transform, no offset
        node.clipActive = true;
        node.clipX = 0.0f; node.clipY = 0.0f; node.clipW = 16.0f; node.clipH = 16.0f;
        auto img = dst->composite_node_from(*src, node, black);
        REQUIRE(img.has_value());
        // Only the top-left quarter is written; the other three quarters stay the
        // black clear (this also exercises the logical-y -> framebuffer-row flip).
        CHECK(lpx(*img, 8, 8).b > 200);    // top-left: inside the clip
        CHECK(lpx(*img, 24, 8).b < 40);    // top-right: clipped (x)
        CHECK(lpx(*img, 8, 24).b < 40);    // bottom-left: clipped (y)
        CHECK(lpx(*img, 24, 24).b < 40);   // bottom-right: clipped (x+y)
    }
}

// S1591 (Stage 3.2 / G-live) — RECURSIVE per-visual layer composite: a node's OWN
// content is FLATTENED into a private layer FIRST (overlapping primitives blend
// against each other at local alpha), THEN the node alpha is applied ONCE to the
// whole flattened sub-tree — the WPF `composite_tree` group semantic, NOT the
// per-primitive fold. On the device this must DIVERGE from the per-primitive model
// at the overlap: two OPAQUE overlapping rects (red then blue) at node alpha 0.5
// yield the blue sibling at ~half strength with NO red underneath (flatten→alpha
// once), whereas per-primitive (each item alpha 0.5 blended separately) double-
// blends and leaves a substantial red component at the overlap.
TEST_CASE("S1591 Stage 3.2: recursive per-visual layer composite == group, != per-primitive")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // --- GROUP model: one node, two OPAQUE overlapping rects, node alpha 0.5 ---
    ui::CompositeNode root;
    root.alpha = 0.5;
    root.items.push_back(ui::solid_rect(0, 0, 24, 24, ui::Color4{1, 0, 0, 1}));   // red  [0,24)
    root.items.push_back(ui::solid_rect(8, 8, 24, 24, ui::Color4{0, 0, 1, 1}));   // blue [8,32)

    auto dst = presentation::RenderTarget::create(opts);
    REQUIRE(dst);
    auto group = dst->composite_tree_from(root, black);
    REQUIRE(group.has_value());

    // red-only region: red at half strength.
    CHECK(lpx(*group, 4, 4).r > 120);
    CHECK(lpx(*group, 4, 4).b < 60);
    // overlap: blue sibling flattened over red FIRST (opaque), then alpha 0.5 ONCE —
    // so red is GONE from the overlap (blue opaque covered it), blue at half strength.
    const RGBA gOverlap = lpx(*group, 16, 16);
    CHECK(gOverlap.r < 40);
    CHECK(gOverlap.b > 120);
    // blue-only region.
    CHECK(lpx(*group, 28, 28).b > 120);

    // --- PER-PRIMITIVE model: the SAME two rects at alpha 0.5 each, blended separately ---
    auto prim = presentation::RenderTarget::create(opts);
    REQUIRE(prim);
    REQUIRE(prim->set_items({
        ui::solid_rect(0, 0, 24, 24, ui::Color4{1, 0, 0, 0.5f}),
        ui::solid_rect(8, 8, 24, 24, ui::Color4{0, 0, 1, 0.5f}),
    }));
    REQUIRE(prim->render_layer());
    presentation::Impl::ImageBuffer primImg;
    REQUIRE(prim->read_layer(primImg));
    // overlap double-blends: a substantial red component survives (the divergence).
    CHECK(lpx(primImg, 16, 16).r > 80);

    // The group's overlap carries DISTINCTLY LESS red than the per-primitive fold —
    // the observable proof the per-visual layer composite reproduces WPF, not the fold.
    CHECK(gOverlap.r + 40 < lpx(primImg, 16, 16).r);
}

// S1591 (Stage 3.2 / G-live) — RECURSION: a child node's own layer is allocated,
// its content rendered in LOCAL space, then composited into the parent under the
// child's SetOffset and SetAlpha (the group alpha applied once). Asserts on device:
// the child's local fill appears only where the offset places it, at the child alpha.
TEST_CASE("S1591 Stage 3.2: nested child layer carries its offset + alpha through the tree")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // root (alpha 1, no content) with ONE child node: child fills its LOCAL [0,16)x[0,16)
    // blue, is offset +8 in x, and carries alpha 0.5.
    ui::CompositeNode child;
    child.alpha   = 0.5;
    child.offsetX = 8.0f;
    child.offsetY = 0.0f;
    child.items.push_back(ui::solid_rect(0, 0, 16, 16, ui::Color4{0, 0, 1, 1}));

    ui::CompositeNode root;
    root.alpha = 1.0;
    root.children.push_back(child);

    auto dst = presentation::RenderTarget::create(opts);
    REQUIRE(dst);
    auto img = dst->composite_tree_from(root, black);
    REQUIRE(img.has_value());

    // The child's fill lands at [8,24)x[0,16) (local + offset) at half strength ...
    const RGBA in = lpx(*img, 12, 8);
    CHECK(in.b > 120);
    CHECK(in.b < 230);   // ~half strength (child alpha 0.5 applied once)
    CHECK(in.r < 60);
    // ... and NOT at its local origin (the offset moved the whole child layer).
    CHECK(lpx(*img, 2, 8).b < 40);
    // ... nor outside the child's content once offset (transparent layer elsewhere).
    CHECK(lpx(*img, 12, 24).b < 40);
}

// S1591 (Stage 3.5 substrate / G-live) — the LIVE offscreen sink drives a REAL
// multi-node UIElement tree end to end: `RenderTarget::invalidate` builds the
// faithful WPF composition-node TREE from the real arranged tree
// (`build_composition_tree`) and `render_to` composites it PER-VISUAL
// (`composite_tree_from`) — no per-primitive fold. DEVICE proof of the whole
// real-tree pipeline (the earlier device cases built `CompositeNode`s by hand;
// this one builds them from actual `UIElement`s through `invalidate`/`render`).
//   root(opacity 0.5, red) OWNS child(opacity 0.5, blue), both full-buffer OPAQUE.
//   The per-visual composite flattens child(blue) over the parent's own content
//   (red) in the parent layer -> PURPLE; then the parent alpha 0.5 is applied
//   ONCE -> ~(128,0,128,128). A flat group / per-primitive fold would instead
//   flatten blue over red to PURE BLUE — so a surviving RED channel proves the
//   real-tree per-node composition drove the render, not the flat encode.
TEST_CASE("S1591 Stage 3.5: render_to of a REAL multi-node tree == per-visual group")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    // REAL core tree: root(opacity 0.5) OWNS child(opacity 0.5); each records an
    // OPAQUE full-buffer rect (root red, child blue) through the injected seam.
    UIElement root;
    (void)root.set_opacity(0.5);
    UIElement* child = root.create_child<UIElement>();
    REQUIRE(child != nullptr);
    (void)child->set_opacity(0.5);

    auto vis = [](const UIElement& e) -> ui::ElementVisual {
        ui::ElementVisual ev;
        ev.kind = ui::MaterialKind::Solid;
        const bool isChild = (e.parent() != nullptr);
        ev.item = isChild
            ? ui::solid_rect(0, 0, 32, 32, ui::Color4{0, 0, 1, 1})   // child: blue
            : ui::solid_rect(0, 0, 32, 32, ui::Color4{1, 0, 0, 1});  // root:  red
        return ev;
    };

    auto rt = presentation::RenderTarget::create(opts);
    REQUIRE(rt);
    rt->set_visual_of(vis);
    REQUIRE(rt->set_root(&root));
    rt->set_frame_size(32u, 32u);
    REQUIRE(rt->invalidate());
    auto img = rt->render();
    REQUIRE(img.has_value());

    const RGBA px = lpx(*img, 16, 16);
    // Per-node TREE composite: child(blue @0.5) over the parent's red content in
    // the parent layer -> purple; parent alpha 0.5 applied ONCE -> ~(128,0,128,128).
    CHECK(px.a > 90);
    CHECK(px.a < 175);
    CHECK(px.r > 90);   // red survives -> per-node alpha, NOT a flat-group blue cover
    CHECK(px.b > 90);   // the blue child content is present
    CHECK(px.g < 60);
}

// S1591 (Stage 3.5) — the WINDOW-present substrate: `composite_tree_to_layer`
// composites the SAME per-visual tree into THIS target's image with NO CPU readback
// (GPU→GPU), leaving it sample-ready for `blit_layer`. DEVICE proof it is
// pixel-faithful to the proven `composite_tree_from` (readback) form: the same
// group tree composited both ways yields identical pixels. This is the composite
// half of the window path (the blit half multi-targets the swapchain pass, proven
// in the viewer lane; here the composite core is device-asserted).
TEST_CASE("S1591 Stage 3.5: composite_tree_to_layer (GPU) == composite_tree_from (readback)")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // Group node: two OPAQUE overlapping rects, node alpha 0.5 (the Stage 3.2 tree).
    ui::CompositeNode root;
    root.alpha = 0.5;
    root.items.push_back(ui::solid_rect(0, 0, 24, 24, ui::Color4{1, 0, 0, 1}));   // red  [0,24)
    root.items.push_back(ui::solid_rect(8, 8, 24, 24, ui::Color4{0, 0, 1, 1}));   // blue [8,32)

    // A) the readback reference form.
    auto a = presentation::RenderTarget::create(opts);
    REQUIRE(a);
    auto ref = a->composite_tree_from(root, black);
    REQUIRE(ref.has_value());

    // B) the no-readback GPU→GPU form (the window substrate), then read its layer.
    auto b = presentation::RenderTarget::create(opts);
    REQUIRE(b);
    REQUIRE(b->composite_tree_to_layer(root, black));
    REQUIRE(b->is_layer_sample_ready());   // left sample-ready for blit_layer
    presentation::Impl::ImageBuffer got;
    REQUIRE(b->read_layer(got));

    // Identical per-visual composite pixels (same pipelines, same math).
    const int pts[3][2] = { { 4, 4 }, { 16, 16 }, { 28, 28 } };
    for (int i = 0; i < 3; ++i)
    {
        const RGBA p = lpx(*ref, pts[i][0], pts[i][1]);
        const RGBA q = lpx(got,  pts[i][0], pts[i][1]);
        CHECK(std::abs(p.r - q.r) <= 8);
        CHECK(std::abs(p.g - q.g) <= 8);
        CHECK(std::abs(p.b - q.b) <= 8);
        CHECK(std::abs(p.a - q.a) <= 8);
    }
    // And the group semantics hold on the GPU→GPU result: overlap is group-composited
    // (blue opaque cover first, alpha once) -> red gone; red-only region stays red.
    CHECK(lpx(got, 16, 16).r < 40);
    CHECK(lpx(got, 16, 16).b > 120);
    CHECK(lpx(got, 4, 4).r > 120);
}

// ============================================================================
// S1591 (Stage 3.5) - "write twice, diff": the WINDOW present BLIT must equal the
// proven offscreen composite. We render the SAME composition tree twice on the GPU:
//   (B) the ORACLE  - composite_tree_from() read back offscreen (already proven), and
//   (A) the WINDOW  - blit_selfcheck(): spawn a source layer -> composite it ->
//                     BLIT it into a render pass (the exact window blit, but onto an
//                     offscreen framebuffer) -> read back.
// Assert EVERY pixel matches. This proves the blit into a swapchain-like pass is
// faithful WITHOUT a live window / human eyeball.
// ============================================================================
TEST_CASE("S1591 Stage 3.5: window BLIT == offscreen composite (write twice, diff)")
{
    Stack s;
    REQUIRE(s.build());

    presentation::RenderTargetOptions opts;
    opts.loader     = &s.loader;
    opts.device     = s.device.get();
    opts.sceneSpec  = s.scene_spec();
    opts.logicalW   = 32u;
    opts.logicalH   = 32u;
    opts.bufferCapW = 32u;
    opts.bufferCapH = 32u;

    // Opaque background so the oracle and the blit (which clears its dest to
    // transparent, then composites the opaque source layer over it) agree on alpha.
    const float clear[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // A representative tree: full-frame red, a translucent blue band over the top
    // half (a wrong per-primitive fold would drift here), at group alpha 1.
    ui::CompositeNode tree;
    tree.alpha = 1.0f;
    tree.items.push_back(ui::solid_rect(0.0f, 0.0f, 32.0f, 32.0f, ui::Color4{ 1, 0, 0, 1 }));
    tree.items.push_back(ui::solid_rect(0.0f, 0.0f, 32.0f, 16.0f, ui::Color4{ 0, 0, 1, 0.5f }));

    // (B) ORACLE: the proven offscreen composite.
    auto refTgt = presentation::RenderTarget::create(opts);
    REQUIRE(refTgt);
    auto refImg = refTgt->composite_tree_from(tree, clear);
    REQUIRE(refImg.has_value());

    // (A) WINDOW blit path: spawn source -> composite -> blit into a pass -> read.
    auto blitTgt = presentation::RenderTarget::create(opts);
    REQUIRE(blitTgt);
    blitTgt->set_frame_size(32u, 32u);
    REQUIRE(blitTgt->blit_selfcheck(tree, clear));
    presentation::Impl::ImageBuffer blitImg;
    REQUIRE(blitTgt->read_layer(blitImg));

    // Diff EVERY pixel; the blit's sRGB decode+encode roundtrip allows a tiny LSB
    // drift, hence the small tolerance (bit-exact is not required, faithfulness is).
    REQUIRE(refImg->width == blitImg.width);
    REQUIRE(refImg->height == blitImg.height);
    int maxDiff = 0;
    for (std::uint32_t y = 0; y < blitImg.height; ++y)
    {
        for (std::uint32_t x = 0; x < blitImg.width; ++x)
        {
            const RGBA a = lpx(*refImg, static_cast<int>(x), static_cast<int>(y));
            const RGBA b = lpx(blitImg, static_cast<int>(x), static_cast<int>(y));
            maxDiff = std::max(maxDiff, std::abs(static_cast<int>(a.r) - static_cast<int>(b.r)));
            maxDiff = std::max(maxDiff, std::abs(static_cast<int>(a.g) - static_cast<int>(b.g)));
            maxDiff = std::max(maxDiff, std::abs(static_cast<int>(a.b) - static_cast<int>(b.b)));
            maxDiff = std::max(maxDiff, std::abs(static_cast<int>(a.a) - static_cast<int>(b.a)));
        }
    }
    CHECK(maxDiff <= 6);

    // Sanity: the translucent band is blue-ish (top) and the plain region red (bottom).
    const RGBA top = lpx(blitImg, 16, 4);
    const RGBA bot = lpx(blitImg, 16, 28);
    CHECK(top.b > 90);
    CHECK(bot.r > 150);
    CHECK(bot.b < 60);
}


