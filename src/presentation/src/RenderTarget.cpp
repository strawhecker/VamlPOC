// S640a — vaml::presentation::RenderTarget implementation.
//
// Implements the S640a pure decision seams (headless-testable) + the real
// RenderTarget::create/render_to/resize owner. See RenderTarget.h for the split +
// the zero-drift pairing + the RESIZE-BUFFER contract + LIFETIMES.

#include <vaml/presentation/RenderTarget.h>
#include <vaml/presentation/VamlRenderer.h> // VisualOf + default_visual_of (the S212 seam)
// S843: drive layout through the PUBLIC UIElement::UpdateLayout() entry
// (UIElement.cs:1630-1633) — the internal driver is not reached directly.

#include <vaml/vulkan/CommandBuffer.h>      // describe_command_buffer_begin, build_render_pass_begin
#include <vaml/vulkan/RenderPass.h>         // RenderPass (offscreen, owned)
#include <vaml/vulkan/Framebuffer.h>        // Framebuffer (offscreen, owned)
#include <vaml/vulkan/ShaderModule.h>       // ShaderModule + quad_vertex_spirv/quad_fragment_spirv
#include <vaml/vulkan/quad/QuadPipeline.h>  // quad::is_srgb_format, quad::ui_projection, QuadPipeline
#include <vaml/vulkan/quad/QuadVertex.h>    // quad::QuadVertex (the fullscreen composite quad)
#include <vaml/presentation/dpi.h>          // S213: dpi::dpi_render_plan (mvp + uiScale)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace vaml::presentation {

// ---------------------------------------------------------------------------
// Pure decision seams + the CPU core (headless-testable)
// ---------------------------------------------------------------------------

namespace Impl {

std::size_t image_buffer_bytes(std::uint32_t width, std::uint32_t height) noexcept
{
    // BGRA = 4 bytes/pixel. Guard the multiply against overflow.
    if (width == 0u || height == 0u)
        return 0u;
    const std::size_t w = static_cast<std::size_t>(width);
    const std::size_t h = static_cast<std::size_t>(height);
    if (w > (SIZE_MAX / 4u) || h > (SIZE_MAX / 4u) / w)
        return SIZE_MAX;
    return w * h * 4u;
}

VkFormat offscreen_format_for(VkFormat windowFormat) noexcept
{
    // ZERO DRIFT: the offscreen target MUST use the same SRGB format as the window's
    // swapchain (so the sRGB-encoded bytes copy_image_to_buffer reads back equal what
    // the window presents). A non-SRGB format -> UNDEFINED (the create guard rejects it).
    return vaml::vulkan::quad::is_srgb_format(windowFormat) ? windowFormat : VK_FORMAT_UNDEFINED;
}

VkExtent2D offscreen_extent_at(std::uint32_t logicalW, std::uint32_t logicalH,
                               std::uint32_t capW, std::uint32_t capH) noexcept
{
    // The record viewport: the logical size CLAMPED to the oversized buffer capacity
    // (never exceeds the buffer). Non-positive/zero -> guarded to 1x1 (no renderable area).
    VkExtent2D e{};
    e.width  = std::clamp(logicalW, 1u, std::max(capW, 1u));
    e.height = std::clamp(logicalH, 1u, std::max(capH, 1u));
    return e;
}

bool resize_buffer_decision(std::uint32_t capW, std::uint32_t capH,
                            std::uint32_t newW, std::uint32_t newH) noexcept
{
    // GROW only when the new size EXCEEDS the single buffer's capacity. A non-positive
    // new size never forces a grow (reuse). FALSE = reuse within capacity (zero churn —
    // the driver's "avoid swapchain churn" mandate).
    if (newW == 0u || newH == 0u)
        return false;
    return newW > capW || newH > capH;
}

Impl::ImageBuffer&
image_buffer_ensure_capacity(Impl::ImageBuffer& out, std::uint32_t w, std::uint32_t h) noexcept
{
    // The external-app RESIZE-BUFFER contract: REUSE the oversized std::vector when it
    // already holds enough bytes (no re-allocation, NEVER shrink); grow ONLY when it
    // MUST (w*h*4 > current size).
    const std::size_t need = image_buffer_bytes(w, h);
    if (out.bgra.size() < need)
        out.bgra.resize(need);
    out.width  = w;
    out.height = h;
    return out;
}

VkBufferImageCopy offscreen_copy_region(std::uint32_t w, std::uint32_t h,
                                        std::uint32_t /*rowPitch*/, VkDeviceSize bufferOffset) noexcept
{
    // The copy region maps the offscreen image onto the staging buffer TIGHTLY
    // PACKED (bufferRowLength/bufferImageHeight = 0 -> the copy uses imageExtent
    // width/height in TEXELS). This is the ONLY correct readback form here: the
    // offscreen image is VK_IMAGE_TILING_OPTIMAL, whose vkGetImageSubresourceLayout
    // rowPitch is NOT a usable linear buffer stride, and VkBufferImageCopy.
    // bufferRowLength is measured in TEXELS, not bytes. The previous "rowPitch-
    // faithful" copy set bufferRowLength = the BYTE pitch (~4*w), so the copy engine
    // strided rows ~4x too far while the CPU memcpy used the byte pitch -> scrambled
    // rows on readback (masked by never having asserted real GPU pixels). Tight
    // packing + a tight memcpy is the faithful readback. The rowPitch parameter is
    // retained for API stability but is deliberately ignored.
    VkBufferImageCopy region{};
    region.bufferOffset      = bufferOffset;
    region.bufferRowLength   = 0u;  // 0 = tightly packed (imageExtent.width texels)
    region.bufferImageHeight = 0u;  // 0 = tightly packed (imageExtent.height texels)
    region.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel       = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount     = 1;
    region.imageOffset = { 0, 0, 0 };
    region.imageExtent = { w, h, 1u };
    return region;
}

const std::vector<RenderTargetLoopStep>& render_target_loop_steps() noexcept
{
    // The fixed per-render sequence (S210 loop-plan precedent): every render_to runs
    // EncodeIfDirty (conditional — only when the scene changed) -> RecordRetained ->
    // CopyToBuffer (always).
    static const std::vector<RenderTargetLoopStep> plan = {
        RenderTargetLoopStep::EncodeIfDirty,
        RenderTargetLoopStep::RecordRetained,
        RenderTargetLoopStep::CopyToBuffer,
    };
    return plan;
}

// ---------------------------------------------------------------------------
// S1591 (Stage 3.3 remainder) — node-property composition seams (headless)
// ---------------------------------------------------------------------------

ClipRect clip_rect_intersect(const ClipRect& a, const ClipRect& b) noexcept
{
    if (!a.active)
        return b;
    if (!b.active)
        return a;
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.x + a.w, b.x + b.w);
    const float y1 = std::min(a.y + a.h, b.y + b.h);
    ClipRect r;
    r.active = true;
    r.x = x0;
    r.y = y0;
    r.w = x1 - x0;  // may be <= 0 (a fully-culled intersection) — kept ACTIVE
    r.h = y1 - y0;
    return r;
}

VkRect2D clip_rect_to_scissor(const ClipRect& c, std::uint32_t extentW, std::uint32_t extentH) noexcept
{
    VkRect2D s{};
    if (!c.active)
    {
        s.offset = { 0, 0 };
        s.extent = { extentW, extentH };
        return s;
    }
    const float fw = static_cast<float>(extentW);
    const float fh = static_cast<float>(extentH);
    // Logical clip rect, clamped to the target in LOGICAL space (y-DOWN).
    const float x0 = std::max(0.0f, c.x);
    const float y0 = std::max(0.0f, c.y);
    const float x1 = std::min(fw, c.x + c.w);
    const float y1 = std::min(fh, c.y + c.h);
    if (x1 <= x0 || y1 <= y0)
    {
        s.offset = { 0, 0 };
        s.extent = { 0u, 0u };  // fully culled -> zero-area scissor
        return s;
    }
    const std::int32_t fbX = static_cast<std::int32_t>(std::floor(x0));
    const std::int32_t fbW = static_cast<std::int32_t>(std::ceil(x1)) - fbX;
    // Logical y -> framebuffer row: fbRow = H - 1 - logicalY (the ui_projection
    // NDC-y-down convention). Logical [y0, y1] -> framebuffer rows
    // [H - y1, H - y0].
    const std::int32_t fbY = static_cast<std::int32_t>(std::floor(fh - y1));
    const std::int32_t fbH = static_cast<std::int32_t>(std::ceil(fh - y0)) - fbY;
    s.offset = { fbX, fbY };
    s.extent = { static_cast<std::uint32_t>(std::max(0, fbW)),
                 static_cast<std::uint32_t>(std::max(0, fbH)) };
    return s;
}

vaml::vulkan::quad::Mat4
compose_world_mat4(const vaml::Matrix2D& t, float offsetX, float offsetY) noexcept
{
    // Column-major 4x4 embedding the 2x3 affine (z/w identity). Column-vector
    // convention: v' = M * v. The offset is a parent-space translation applied
    // AFTER the transform (WPF TransformToOuterSpace: `m = transform; m.Translate`),
    // so it folds into the translation column (dx,dy) as `+ offset`.
    vaml::vulkan::quad::Mat4 m{};
    m[0]  = t.m11;  m[1]  = t.m21;  m[2]  = 0.0f;  m[3]  = 0.0f;   // column 0
    m[4]  = t.m12;  m[5]  = t.m22;  m[6]  = 0.0f;  m[7]  = 0.0f;   // column 1
    m[8]  = 0.0f;   m[9]  = 0.0f;   m[10] = 1.0f;  m[11] = 0.0f;   // column 2
    m[12] = t.dx + offsetX;                                        // column 3 (translation)
    m[13] = t.dy + offsetY;
    m[14] = 0.0f;
    m[15] = 1.0f;
    return m;
}

vaml::vulkan::quad::Mat4
mat4_multiply(const vaml::vulkan::quad::Mat4& a, const vaml::vulkan::quad::Mat4& b) noexcept
{
    // Column-major product c = a * b (each c column = a * (b column)).
    vaml::vulkan::quad::Mat4 c{};
    for (int col = 0; col < 4; ++col)
    {
        for (int row = 0; row < 4; ++row)
        {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
                sum += a[k * 4 + row] * b[col * 4 + k];
            c[col * 4 + row] = sum;
        }
    }
    return c;
}

} // namespace Impl

// ---------------------------------------------------------------------------
// The real offscreen owner (RAII; move-only)
// ---------------------------------------------------------------------------

namespace {

// Fetches the physical device's memory properties via the loader (the Device's
// physical handle is queried through the loader's bound entry). The payload is the
// borrowed physical device; the loader's vkGetPhysicalDeviceMemoryProperties must
// be bound (S163 — the S640a/offscreen path only ever runs on a real device).
VkPhysicalDeviceMemoryProperties
memory_properties(const vaml::vulkan::VulkanLoader& vk, VkPhysicalDevice physical) noexcept
{
    VkPhysicalDeviceMemoryProperties mp{};
    if (vk.vkGetPhysicalDeviceMemoryProperties && physical)
        vk.vkGetPhysicalDeviceMemoryProperties(physical, &mp);
    return mp;
}

// Finds a memory type index in `bits` that satisfies ALL of the required `props`
// (a subset bitmap). Returns UINT32_MAX if none.
std::uint32_t find_memory_type(const VkPhysicalDeviceMemoryProperties& mp,
                               std::uint32_t bits, VkMemoryPropertyFlags props) noexcept
{
    for (std::uint32_t i = 0; i < mp.memoryTypeCount; ++i)
    {
        if ((bits & (1u << i)) != 0 &&
            (mp.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    return UINT32_MAX;
}

// The offscreen RAII resources OWNED by a RenderTarget (destroyed in reverse build
// order on host destruction). Built + filled by RenderTarget::create. The borrowed
// Device is captured so the exceed-capacity grow can re-probe memory + rebuild the
// render pass.
struct OffscreenResources
{
    // --- the single oversized offscreen color image ---
    VkImage        image       = VK_NULL_HANDLE;
    VkDeviceMemory imageMemory = VK_NULL_HANDLE;
    VkImageView    imageView   = VK_NULL_HANDLE;

    // --- the compatible color-only render pass + the framebuffer over the image view ---
    std::unique_ptr<vaml::vulkan::RenderPass>  renderPass;
    std::unique_ptr<vaml::vulkan::Framebuffer> framebuffer;

    // --- the command pool + ONE command buffer (the S166 shape) ---
    VkCommandPool    commandPool   = VK_NULL_HANDLE;
    VkCommandBuffer  commandBuffer = VK_NULL_HANDLE;

    // --- the host-visible staging buffer the image is copied into ---
    VkBuffer         stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory   stagingMemory = VK_NULL_HANDLE;
    std::size_t      stagingBytes  = 0;

    // S1591 (Stage 3.1) — the SAMPLABLE layer surface: the offscreen image is
    // created with SAMPLED usage and paired with a clamp/linear sampler, so a
    // parent offscreen composite pass can bind (image_view, sampler) as a
    // texture and sample this layer. The sampler is a device object owned here.
    VkSampler        sampler    = VK_NULL_HANDLE;
    VkImageUsageFlags imageUsage = 0;   // the created image usage (asserted SAMPLED)

    // S1591 (Stage 3.3 substrate) — the image's CURRENT layout (tracked so a
    // make_layer_samplable() transition uses a correct oldLayout). Reset to
    // UNDEFINED on (re)create; set to TRANSFER_SRC after a render_to copy; set to
    // SHADER_READ_ONLY_OPTIMAL after make_layer_samplable().
    VkImageLayout imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    // --- capsule metadata ---
    VkFormat     colorFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D   capacity{ 0, 0 };
    VkQueue      queue       = VK_NULL_HANDLE;

    const vaml::vulkan::VulkanLoader* loader_ = nullptr;  // borrowed
    const vaml::vulkan::Device*    device_ = nullptr;  // borrowed
    VkDevice                       native_ = VK_NULL_HANDLE;
    VkPhysicalDevice               physical_ = VK_NULL_HANDLE;

    ~OffscreenResources();
};

OffscreenResources::~OffscreenResources()
{
    if (!loader_ || !native_)
        return;
    // Reverse build order: -> sampler -> staging -> command buffer/pool ->
    // framebuffer -> render pass -> image view -> image/memory.
    if (sampler)
        loader_->vkDestroySampler(native_, sampler, nullptr);
    sampler = VK_NULL_HANDLE;
    if (stagingBuffer)
        loader_->vkDestroyBuffer(native_, stagingBuffer, nullptr);
    stagingBuffer = VK_NULL_HANDLE;
    if (stagingMemory)
        loader_->vkFreeMemory(native_, stagingMemory, nullptr);
    stagingMemory = VK_NULL_HANDLE;
    if (commandPool)
    {
        if (commandBuffer)
            loader_->vkFreeCommandBuffers(native_, commandPool, 1u, &commandBuffer);
        commandBuffer = VK_NULL_HANDLE;
        loader_->vkDestroyCommandPool(native_, commandPool, nullptr);
        commandPool = VK_NULL_HANDLE;
    }
    framebuffer.reset();
    renderPass.reset();
    if (imageView)
        loader_->vkDestroyImageView(native_, imageView, nullptr);
    imageView = VK_NULL_HANDLE;
    if (image)
        loader_->vkDestroyImage(native_, image, nullptr);
    image = VK_NULL_HANDLE;
    if (imageMemory)
        loader_->vkFreeMemory(native_, imageMemory, nullptr);
    imageMemory = VK_NULL_HANDLE;
}

// (Re)creates the offscreen color image + memory + view + the compatible render pass +
// framebuffer at `cap`. Shared by create() and the exceed-capacity resize grow. On
// success returns the new render-pass native handle; on failure rolls back (leaves the
// image/framebuffer/pass cleared) and returns VK_NULL_HANDLE. The command pool + staging
// buffer are created SEPARATELY (once, retained across grows).
VkRenderPass
recreate_image_target(OffscreenResources& d, VkExtent2D cap)
{
    if (!d.loader_ || !d.device_ || !d.native_)
        return VK_NULL_HANDLE;
    const vaml::vulkan::VulkanLoader& vk = *d.loader_;
    const VkDevice vkDevice = d.native_;
    if (cap.width == 0u || cap.height == 0u || d.colorFormat == VK_FORMAT_UNDEFINED)
        return VK_NULL_HANDLE;

    // Tear down any prior image/framebuffer/pass before recreating.
    d.framebuffer.reset();
    d.renderPass.reset();
    if (d.imageView)
        vk.vkDestroyImageView(vkDevice, d.imageView, nullptr);
    d.imageView = VK_NULL_HANDLE;
    if (d.image)
        vk.vkDestroyImage(vkDevice, d.image, nullptr);
    d.image = VK_NULL_HANDLE;
    if (d.imageMemory)
        vk.vkFreeMemory(vkDevice, d.imageMemory, nullptr);
    d.imageMemory = VK_NULL_HANDLE;
    d.capacity = cap;
    d.imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;  // a (re)created image starts undefined

    // --- 1) the offscreen color image (COLOR_ATTACHMENT | TRANSFER_SRC) ---
    {
        VkImageCreateInfo ici{};
        ici.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        ici.imageType     = VK_IMAGE_TYPE_2D;
        ici.format        = d.colorFormat;
        ici.extent        = { cap.width, cap.height, 1u };
        ici.mipLevels     = 1u;
        ici.arrayLayers   = 1u;
        ici.samples       = VK_SAMPLE_COUNT_1_BIT;
        ici.tiling        = VK_IMAGE_TILING_OPTIMAL;
        // S1591 (Stage 3.1) — the offscreen image is a SAMPLABLE LAYER TARGET:
        // COLOR_ATTACHMENT (rendered into by the retained scene) | TRANSFER_SRC
        // (the S640a readback copy) | SAMPLED (the S482/S483 per-visual offscreen
        // composite samples this layer). Adding SAMPLED makes the same proven
        // render-to-texture target consumable as a texture by a parent composite
        // pass — the substrate the live group composite (G-live) chains into.
        ici.usage         = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                            VK_IMAGE_USAGE_SAMPLED_BIT;
        d.imageUsage      = ici.usage;
        ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (vk.vkCreateImage(vkDevice, &ici, nullptr, &d.image) != VK_SUCCESS)
            return VK_NULL_HANDLE;
    }
    // --- 2) device-local memory for the image ---
    {
        VkMemoryRequirements mr{};
        vk.vkGetImageMemoryRequirements(vkDevice, d.image, &mr);
        const auto mp = memory_properties(vk, d.physical_);
        const std::uint32_t memIndex = find_memory_type(mp, mr.memoryTypeBits,
                                                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (memIndex == UINT32_MAX)
            return VK_NULL_HANDLE;
        VkMemoryAllocateInfo mai{};
        mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        mai.allocationSize  = mr.size;
        mai.memoryTypeIndex = memIndex;
        if (vk.vkAllocateMemory(vkDevice, &mai, nullptr, &d.imageMemory) != VK_SUCCESS)
            return VK_NULL_HANDLE;
        if (vk.vkBindImageMemory(vkDevice, d.image, d.imageMemory, 0u) != VK_SUCCESS)
            return VK_NULL_HANDLE;
    }
    // --- 3) the image view ---
    {
        VkImageViewCreateInfo ivc{};
        ivc.sType            = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivc.image            = d.image;
        ivc.viewType         = VK_IMAGE_VIEW_TYPE_2D;
        ivc.format           = d.colorFormat;
        ivc.components       = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
                                 VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY };
        ivc.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
        if (vk.vkCreateImageView(vkDevice, &ivc, nullptr, &d.imageView) != VK_SUCCESS)
            return VK_NULL_HANDLE;
    }

    // --- 4) the compatible color-only render pass (SRGB, MSAA 1, color-only) ---
    d.renderPass = vaml::vulkan::RenderPass::create(*d.loader_, *d.device_, d.colorFormat,
                                                    /*depth=*/std::nullopt,
                                                    /*sampleCount=*/VK_SAMPLE_COUNT_1_BIT);
    if (!d.renderPass)
        return VK_NULL_HANDLE;

    // --- 5) the framebuffer over the image view at CAPACITY (the oversized target) ---
    d.framebuffer = vaml::vulkan::Framebuffer::create(
        *d.loader_, *d.device_, d.renderPass->render_pass(), cap,
        { d.imageView }, /*depth=*/std::nullopt);
    if (!d.framebuffer)
        return VK_NULL_HANDLE;

    return d.renderPass->render_pass();
}

} // namespace

struct RenderTarget::DeviceOwner : public OffscreenResources
{
    using OffscreenResources::OffscreenResources;
};

std::unique_ptr<RenderTarget>
RenderTarget::create(const RenderTargetOptions& opts)
{
    if (!opts.loader || !opts.device || !opts.device->device())
        return nullptr;
    // Guard: the scene color format MUST be SRGB (the zero-drift pairing).
    const VkFormat offFormat = Impl::offscreen_format_for(opts.sceneSpec.colorFormat);
    if (offFormat == VK_FORMAT_UNDEFINED)
        return nullptr;
    // The offscreen copy + the pipeline/framebuffer/command entries must be live.
    if (!opts.loader->has_offscreen_loader() || !opts.loader->has_render_loader() ||
        !opts.loader->has_command_loader() || !opts.loader->has_quad_loader())
        return nullptr;
    if (!opts.logicalW || !opts.logicalH)
        return nullptr;

    // Capacity defaults to the initial logical size (an exact-fit single buffer).
    const std::uint32_t capW = (opts.bufferCapW > 0u) ? opts.bufferCapW : opts.logicalW;
    const std::uint32_t capH = (opts.bufferCapH > 0u) ? opts.bufferCapH : opts.logicalH;

    std::unique_ptr<RenderTarget> host(new RenderTarget());
    host->logicalW_   = opts.logicalW;
    host->logicalH_   = opts.logicalH;
    host->bufferCapW_ = capW;
    host->bufferCapH_ = capH;
    host->visualOf_   = opts.sceneSpec.colorFormat ? vaml::presentation::default_visual_of()
                                                   : vaml::presentation::VisualOf();
    host->onResize_   = opts.on_resize;
    host->ctx_        = opts;   // retained so composite_tree_from can spawn per-visual layers

    auto dev = std::make_unique<DeviceOwner>();
    dev->loader_     = opts.loader;
    dev->device_     = opts.device;
    dev->native_     = opts.device->device();
    dev->queue       = opts.device->graphics_queue();
    dev->physical_   = opts.device->physical_device();
    dev->colorFormat = offFormat;

    // --- the offscreen image target at the oversized CAPACITY ---
    const VkRenderPass rp = recreate_image_target(*dev, { capW, capH });
    if (rp == VK_NULL_HANDLE)
        return nullptr;
    host->renderPass_ = rp;

    // --- the command pool + ONE command buffer (the S166 shape) ---
    {
        const auto poolInfo = vaml::vulkan::describe_command_pool(opts.device->queue_family());
        if (opts.loader->vkCreateCommandPool(dev->native_, &poolInfo, nullptr, &dev->commandPool) != VK_SUCCESS)
            return nullptr;
        const auto allocInfo = vaml::vulkan::describe_command_buffer_alloc(dev->commandPool, 1u);
        if (opts.loader->vkAllocateCommandBuffers(dev->native_, &allocInfo, &dev->commandBuffer) != VK_SUCCESS)
            return nullptr;
    }

    // --- the host-visible staging buffer (the copy_image_to_buffer destination) ---
    {
        const VkDeviceSize imageBytes = static_cast<VkDeviceSize>(capW) * capH * 4u;
        VkBufferCreateInfo bci{};
        bci.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bci.size        = imageBytes;
        bci.usage       = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (opts.loader->vkCreateBuffer(dev->native_, &bci, nullptr, &dev->stagingBuffer) != VK_SUCCESS)
            return nullptr;

        VkMemoryRequirements mr{};
        opts.loader->vkGetBufferMemoryRequirements(dev->native_, dev->stagingBuffer, &mr);
        const auto mp = memory_properties(*opts.loader, dev->physical_);
        std::uint32_t memIndex = find_memory_type(
            mp, mr.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (memIndex == UINT32_MAX)
            memIndex = find_memory_type(mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
        if (memIndex == UINT32_MAX)
            return nullptr;
        VkMemoryAllocateInfo mai{};
        mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        mai.allocationSize  = mr.size;
        mai.memoryTypeIndex = memIndex;
        if (opts.loader->vkAllocateMemory(dev->native_, &mai, nullptr, &dev->stagingMemory) != VK_SUCCESS)
            return nullptr;
        if (opts.loader->vkBindBufferMemory(dev->native_, dev->stagingBuffer, dev->stagingMemory, 0u) != VK_SUCCESS)
            return nullptr;
        dev->stagingBytes = static_cast<std::size_t>(imageBytes);
    }

    // --- S1591 (Stage 3.1) — the SAMPLER for the samplable layer surface ---
    // A clamp-to-edge, linear-filtered, single-mip sampler: the offscreen image is
    // sampled by a parent composite pass (S482/S483) as a texture. Created once
    // (independent of image; survives an exceed-capacity image grow).
    {
        VkSamplerCreateInfo sci{};
        sci.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        sci.magFilter               = VK_FILTER_LINEAR;
        sci.minFilter               = VK_FILTER_LINEAR;
        sci.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sci.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sci.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sci.compareEnable           = VK_FALSE;
        sci.minLod                  = 0.0f;
        sci.maxLod                  = 0.0f;
        sci.maxAnisotropy           = 1.0f;
        if (opts.loader->vkCreateSampler(dev->native_, &sci, nullptr, &dev->sampler) != VK_SUCCESS)
            return nullptr;
    }

    // --- the RETAINED SceneRenderer over the SAME scene spec (zero drift) ---
    host->sceneRenderer_ = vaml::vulkan::ui::SceneRenderer::create(*opts.loader, *opts.device, opts.sceneSpec);
    if (!host->sceneRenderer_)
        return nullptr;

    host->dev_ = std::move(dev);
    return host;
}

RenderTarget::RenderTarget() = default;
RenderTarget::RenderTarget(RenderTarget&&) noexcept = default;
RenderTarget& RenderTarget::operator=(RenderTarget&&) noexcept = default;
RenderTarget::~RenderTarget() = default;

// S1591 (Stage 3.1) — the samplable layer surface accessors. These expose the
// owned offscreen image / image view / sampler / usage so a parent offscreen
// composite pass (S482/S483, G-live) can bind this layer as a sampled texture.
VkImage RenderTarget::layer_image() const noexcept
{
    return dev_ ? dev_->image : VK_NULL_HANDLE;
}

VkImageView RenderTarget::layer_image_view() const noexcept
{
    return dev_ ? dev_->imageView : VK_NULL_HANDLE;
}

VkSampler RenderTarget::layer_sampler() const noexcept
{
    return dev_ ? dev_->sampler : VK_NULL_HANDLE;
}

VkImageUsageFlags RenderTarget::layer_image_usage() const noexcept
{
    return dev_ ? dev_->imageUsage : 0u;
}

bool RenderTarget::is_samplable() const noexcept
{
    return dev_ && dev_->image != VK_NULL_HANDLE && dev_->imageView != VK_NULL_HANDLE &&
           dev_->sampler != VK_NULL_HANDLE &&
           (dev_->imageUsage & VK_IMAGE_USAGE_SAMPLED_BIT) != 0u;
}

// S1591 (Stage 3.3 substrate) — transition the rendered layer into a SHADER-READABLE
// layer: ONE image-layout barrier to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL on the
// offscreen queue, so a parent offscreen composite pass (S482/S483, G-live) can bind
// it via layer_descriptor() and sample the rendered sub-tree. The barrier makes the
// render-pass / transfer-copy writes visible to the fragment stage.
bool RenderTarget::make_layer_samplable()
{
    if (!is_samplable() || !dev_->commandBuffer || !dev_->queue)
        return false;
    // Already sample-ready: idempotent no-op (the layout is already correct).
    if (layerSampleReady_)
        return true;

    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return false;
    const auto begin = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &begin) != VK_SUCCESS)
        return false;

    VkImageMemoryBarrier barrier{};
    barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout           = dev_->imageLayout;  // TRANSFER_SRC after render_to
    barrier.newLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image               = dev_->image;
    barrier.subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
    barrier.srcAccessMask       = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask       = VK_ACCESS_SHADER_READ_BIT;
    vk.vkCmdPipelineBarrier(dev_->commandBuffer,
                            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0u,
                            0u, nullptr, 0u, nullptr, 1u, &barrier);

    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return false;
    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return false;
    if (vk.vkQueueWaitIdle(dev_->queue) != VK_SUCCESS)
        return false;

    dev_->imageLayout   = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    layerSampleReady_   = true;
    return true;
}

VkDescriptorImageInfo RenderTarget::layer_descriptor() const noexcept
{
    VkDescriptorImageInfo info{};
    if (dev_)
    {
        info.sampler     = dev_->sampler;
        info.imageView   = dev_->imageView;
        info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    return info;
}

// The max source layers a single composite pass draws (Stage 3.2 per-visual
// layers). Each node's child count is small; 256 is generous headroom while
// keeping the multi-quad VBO (256*6 quads) + descriptor pool tiny.
static constexpr std::uint32_t kMaxCompositeQuads = 256u;

// S1591 (Stage 3.3 / G-live) — the lazy composite-pass resources owned by a
// RenderTarget: the S200 quad pipeline (over THIS target's offscreen render pass),
// a descriptor pool (FREE_DESCRIPTOR_SET, kMax sets) + a persistent multi-quad VBO
// (kMax*6 vertices). Built on first use; torn down in reverse.
struct RenderTarget::CompositeOwner
{
    const vaml::vulkan::VulkanLoader* loader = nullptr;
    VkDevice                          native = VK_NULL_HANDLE;
    VkRenderPass                      builtFor = VK_NULL_HANDLE;  // the pass it was built over

    std::unique_ptr<vaml::vulkan::ShaderModule>                     vs;
    std::unique_ptr<vaml::vulkan::ShaderModule>                     fs;
    std::unique_ptr<vaml::vulkan::quad::QuadPipeline>               pipeline;
    VkDescriptorPool                                                pool = VK_NULL_HANDLE;
    VkDescriptorSet                                                 set  = VK_NULL_HANDLE;
    VkBuffer                                                        vbo  = VK_NULL_HANDLE;
    VkDeviceMemory                                                  vboMem = VK_NULL_HANDLE;
    void*                                                           vboMapped = nullptr;

    ~CompositeOwner()
    {
        if (!loader || !native)
            return;
        if (vboMapped)
        {
            loader->vkUnmapMemory(native, vboMem);
            vboMapped = nullptr;
        }
        if (vbo)
            loader->vkDestroyBuffer(native, vbo, nullptr);
        vbo = VK_NULL_HANDLE;
        if (vboMem)
            loader->vkFreeMemory(native, vboMem, nullptr);
        vboMem = VK_NULL_HANDLE;
        if (pool)
            loader->vkDestroyDescriptorPool(native, pool, nullptr);
        pool = VK_NULL_HANDLE;
        pipeline.reset();
        fs.reset();
        vs.reset();
    }
};

bool RenderTarget::ensure_composite_pass()
{
    if (!dev_ || !dev_->loader_ || !dev_->renderPass)
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    const VkRenderPass rp = dev_->renderPass->render_pass();
    if (comp_ && comp_->builtFor == rp)
        return true;

    comp_.reset();
    auto c = std::make_unique<CompositeOwner>();
    c->loader  = dev_->loader_;
    c->native  = dev_->native_;
    c->builtFor = rp;

    c->vs = vaml::vulkan::ShaderModule::create(vk, *dev_->device_, vaml::vulkan::quad_vertex_spirv());
    c->fs = vaml::vulkan::ShaderModule::create(vk, *dev_->device_, vaml::vulkan::quad_fragment_spirv());
    if (!c->vs || !c->fs)
        return false;

    vaml::vulkan::quad::QuadPipelineSpec spec{};
    spec.renderPass     = rp;
    spec.colorFormat    = dev_->colorFormat;
    spec.hasDepth       = false;
    spec.sampleCount    = VK_SAMPLE_COUNT_1_BIT;
    spec.extent         = dev_->capacity;
    spec.vertexModule   = c->vs->shader_module();
    spec.fragmentModule = c->fs->shader_module();
    // Premultiplied-alpha over: the per-visual layers store premultiplied color (a layer
    // rendered over transparent), so group alpha composes correctly ACROSS nesting levels.
    spec.blendMode      = vaml::vulkan::quad::QuadBlendMode::Premultiplied;
    c->pipeline = vaml::vulkan::quad::QuadPipeline::create(vk, *dev_->device_, spec);
    if (!c->pipeline)
        return false;

    // --- the descriptor pool: kMax sets (per-call allocations, never freed within a
    // target's lifetime — a target does a bounded number of composite passes) ---
    VkDescriptorPoolSize psz{};
    psz.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    psz.descriptorCount = kMaxCompositeQuads;
    VkDescriptorPoolCreateInfo pci{};
    pci.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pci.maxSets       = kMaxCompositeQuads;
    pci.poolSizeCount = 1u;
    pci.pPoolSizes    = &psz;
    if (vk.vkCreateDescriptorPool(c->native, &pci, nullptr, &c->pool) != VK_SUCCESS)
        return false;

    // --- the persistent multi-quad VBO (kMax*6 vertices, host-visible + coherent) ---
    VkBufferCreateInfo bci{};
    bci.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size        = static_cast<VkDeviceSize>(kMaxCompositeQuads * 6u * sizeof(vaml::vulkan::quad::QuadVertex));
    bci.usage       = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vk.vkCreateBuffer(c->native, &bci, nullptr, &c->vbo) != VK_SUCCESS)
        return false;
    VkMemoryRequirements mr{};
    vk.vkGetBufferMemoryRequirements(c->native, c->vbo, &mr);
    const auto mp = memory_properties(vk, dev_->physical_);
    std::uint32_t memIndex = find_memory_type(
        mp, mr.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (memIndex == UINT32_MAX)
        memIndex = find_memory_type(mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    if (memIndex == UINT32_MAX)
        return false;
    VkMemoryAllocateInfo mai{};
    mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize  = mr.size;
    mai.memoryTypeIndex = memIndex;
    if (vk.vkAllocateMemory(c->native, &mai, nullptr, &c->vboMem) != VK_SUCCESS)
        return false;
    if (vk.vkBindBufferMemory(c->native, c->vbo, c->vboMem, 0u) != VK_SUCCESS)
        return false;
    if (vk.vkMapMemory(c->native, c->vboMem, 0u, VK_WHOLE_SIZE, 0u, &c->vboMapped) != VK_SUCCESS)
        return false;

    comp_ = std::move(c);
    return true;
}

std::optional<Impl::ImageBuffer>
RenderTarget::record_composite(RenderTarget& source, const vaml::vulkan::quad::Mat4& mvp,
                               const VkRect2D& scissor, float opacity, const float* clearColor)
{
    if (!dev_ || !source.dev_ || !dev_->loader_ || !dev_->renderPass || !dev_->framebuffer ||
        !dev_->commandBuffer || !dev_->stagingBuffer || !dev_->queue)
        return std::nullopt;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    if (!vk.has_texture_loader() || !vk.has_quad_loader() || !vk.vkCmdBindDescriptorSets ||
        !vk.vkCmdSetViewport || !vk.vkCmdSetScissor)
        return std::nullopt;

    // The source layer must be SHADER_READABLE before we can sample it.
    if (!source.is_layer_sample_ready())
    {
        if (!source.make_layer_samplable())
            return std::nullopt;
    }

    // --- lazily build (or rebuild, if the render pass changed) the composite pass ---
    if (!ensure_composite_pass())
        return std::nullopt;
    const VkRenderPass rp = dev_->renderPass->render_pass();

    // --- the record extent (logical clamped to capacity), same as render_to ---
    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return std::nullopt;
    const std::size_t outBytes = Impl::image_buffer_bytes(extent.width, extent.height);
    if (outBytes == 0u || outBytes > dev_->stagingBytes)
        return std::nullopt;

    const float W = static_cast<float>(extent.width);
    const float H = static_cast<float>(extent.height);
    const float a = opacity;

    // --- write the fullscreen quad (two CCW triangles, [0,1,2, 0,2,3]) at logical px.
    // The quad lives in the SOURCE layer's LOCAL pixel space [0,W]x[0,H]; `mvp` folds
    // the projection AND (for composite_node_from) the node's world matrix, so the
    // transformed placement/sampling is handled by the vertex stage. ---
    {
        auto* v = static_cast<vaml::vulkan::quad::QuadVertex*>(comp_->vboMapped);
        const float px[6] = { 0.0f, W, W, 0.0f, W, 0.0f };
        const float py[6] = { 0.0f, 0.0f, H, 0.0f, H, H };
        const float pu[6] = { 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f };
        // The projection places world y=0 at the framebuffer's LAST row, so v must be
        // inverted to make the composite an IDENTITY copy (source row r -> dest row r);
        // without this a composited layer is vertically mirrored (masked by full-frame
        // opaque test content, revealed by per-visual layers with bounded content).
        const float pv[6] = { 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        for (int i = 0; i < 6; ++i)
        {
            v[i].x = px[i]; v[i].y = py[i];
            v[i].u = pu[i]; v[i].v = pv[i];
            // Premultiplied: the fragment yields texture*vColor, and the premultiplied
            // blend adds it directly — so fold the group alpha into RGB as well as A.
            v[i].r = a; v[i].g = a; v[i].b = a; v[i].a = a;
        }
    }

    // --- allocate a fresh descriptor set + bind the source layer as the texture ---
    VkDescriptorSet drawSet = VK_NULL_HANDLE;
    {
        const VkDescriptorSetLayout setLayout = comp_->pipeline->descriptor_set_layout();
        VkDescriptorSetAllocateInfo sai{};
        sai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sai.descriptorPool     = comp_->pool;
        sai.descriptorSetCount = 1u;
        sai.pSetLayouts        = &setLayout;
        if (vk.vkAllocateDescriptorSets(comp_->native, &sai, &drawSet) != VK_SUCCESS)
            return std::nullopt;
        VkDescriptorImageInfo info = source.layer_descriptor();
        VkWriteDescriptorSet w = vaml::vulkan::quad::quad_descriptor_write(
            drawSet, info, info.imageView, info.sampler);
        vk.vkUpdateDescriptorSets(dev_->native_, 1u, &w, 0u, nullptr);
    }

    // --- record: begin pass (clear) -> bind -> push -> draw -> end -> copy back ---
    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return std::nullopt;
    const auto cbb = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &cbb) != VK_SUCCESS)
        return std::nullopt;

    const float clear[4] = {
        clearColor ? clearColor[0] : 0.0f,
        clearColor ? clearColor[1] : 0.0f,
        clearColor ? clearColor[2] : 0.0f,
        clearColor ? clearColor[3] : 0.0f,
    };
    const auto clearValue = vaml::vulkan::describe_clear_value(clear);
    const auto rpBegin = vaml::vulkan::build_render_pass_begin(
        rp, dev_->framebuffer->framebuffer(), extent, clearValue,
        /*hasDepth=*/false, /*hasResolve=*/false);
    vk.vkCmdBeginRenderPass(dev_->commandBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    const VkViewport viewport{ 0.0f, 0.0f, W, H, 0.0f, 1.0f };
    vk.vkCmdSetViewport(dev_->commandBuffer, 0u, 1u, &viewport);
    vk.vkCmdSetScissor(dev_->commandBuffer, 0u, 1u, &scissor);

    vk.vkCmdBindPipeline(dev_->commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                         comp_->pipeline->pipeline());
    const VkDescriptorSet set = drawSet;
    vk.vkCmdBindDescriptorSets(dev_->commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                               comp_->pipeline->pipeline_layout(), 0u, 1u, &set, 0u, nullptr);
    const VkDeviceSize offset = 0u;
    vk.vkCmdBindVertexBuffers(dev_->commandBuffer, 0u, 1u, &comp_->vbo, &offset);

    vaml::vulkan::quad::QuadUniform u{};
    u.mvp     = mvp;
    u.uiScale = 1.0f;
    vk.vkCmdPushConstants(dev_->commandBuffer, comp_->pipeline->pipeline_layout(),
                          VK_SHADER_STAGE_VERTEX_BIT, 0u,
                          static_cast<std::uint32_t>(sizeof(vaml::vulkan::quad::QuadUniform)), &u);

    vk.vkCmdDraw(dev_->commandBuffer, 6u, 1u, 0u, 0u);
    vk.vkCmdEndRenderPass(dev_->commandBuffer);

    // PRESENT_SRC -> TRANSFER_SRC, then copy the composited image into staging.
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout           = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        barrier.newLayout           = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image               = dev_->image;
        barrier.subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
        barrier.srcAccessMask       = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask       = VK_ACCESS_TRANSFER_READ_BIT;
        vk.vkCmdPipelineBarrier(dev_->commandBuffer,
                                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                VK_PIPELINE_STAGE_TRANSFER_BIT, 0u,
                                0u, nullptr, 0u, nullptr, 1u, &barrier);
        dev_->imageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const auto region = Impl::offscreen_copy_region(extent.width, extent.height, 0u, 0u);
    vk.vkCmdCopyImageToBuffer(dev_->commandBuffer, dev_->image,
                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dev_->stagingBuffer, 1u, &region);
    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return std::nullopt;

    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return std::nullopt;
    vk.vkQueueWaitIdle(dev_->queue);

    Impl::ImageBuffer out;
    Impl::image_buffer_ensure_capacity(out, extent.width, extent.height);
    void* mapped = nullptr;
    if (vk.vkMapMemory(dev_->native_, dev_->stagingMemory, 0u, dev_->stagingBytes, 0u, &mapped) != VK_SUCCESS)
        return std::nullopt;
    std::memcpy(out.bgra.data(), static_cast<const std::uint8_t*>(mapped), outBytes);
    vk.vkUnmapMemory(dev_->native_, dev_->stagingMemory);
    return out;
}

std::optional<Impl::ImageBuffer>
RenderTarget::composite_from(RenderTarget& source, float opacity, const float clearColor[4])
{
    // Identity world matrix, full-extent scissor, group alpha as vertex alpha — the
    // group-opacity composite (the leaf CompositionNode case).
    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return std::nullopt;
    const vaml::vulkan::quad::Mat4 mvp =
        vaml::vulkan::quad::ui_projection(extent.width, extent.height, 1.0f);
    const VkRect2D scissor{ { 0, 0 }, { extent.width, extent.height } };
    return record_composite(source, mvp, scissor, opacity, clearColor);
}

std::optional<Impl::ImageBuffer>
RenderTarget::composite_node_from(RenderTarget& source, const vaml::vulkan::ui::CompositeNode& node,
                                  const float clearColor[4])
{
    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return std::nullopt;

    // The node WORLD matrix (transform then offset) folded into the projection:
    // mvp = ui_projection * world. source-local pixels -> world -> clip.
    const vaml::vulkan::quad::Mat4 world = Impl::compose_world_mat4(node.transform, node.offsetX, node.offsetY);
    const vaml::vulkan::quad::Mat4 proj =
        vaml::vulkan::quad::ui_projection(extent.width, extent.height, 1.0f);
    const vaml::vulkan::quad::Mat4 mvp = Impl::mat4_multiply(proj, world);

    // The node's hard region scissor: SetClip (VisualClip/layout) intersected with
    // SetScrollableAreaClip (scrollClip), both in logical root coords, mapped to the
    // framebuffer (y-flip aware) by clip_rect_to_scissor.
    Impl::ClipRect region;
    if (node.clipActive)
    {
        region.active = true;
        region.x = node.clipX; region.y = node.clipY;
        region.w = node.clipW; region.h = node.clipH;
    }
    if (node.scrollClipActive)
    {
        Impl::ClipRect sc;
        sc.active = true;
        sc.x = node.scX; sc.y = node.scY; sc.w = node.scW; sc.h = node.scH;
        region = Impl::clip_rect_intersect(region, sc);
    }
    const VkRect2D scissor = Impl::clip_rect_to_scissor(region, extent.width, extent.height);

    return record_composite(source, mvp, scissor, static_cast<float>(node.alpha), clearColor);
}

// ---------------------------------------------------------------------------
// S1591 (Stage 3.2 / G-live) — per-visual layer allocation + the multi-source
// composite that reproduces `composite_tree`'s math on the GPU.
// ---------------------------------------------------------------------------

bool RenderTarget::set_items(std::vector<vaml::vulkan::ui::DrawItem> items)
{
    if (!sceneRenderer_)
        return false;
    sceneRenderer_->set_scene(items);
    hasItems_ = true;
    dirty_ = true;
    return true;
}

bool RenderTarget::render_layer()
{
    if (!dev_ || !sceneRenderer_ || (!root_ && !hasItems_))
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    if (!dev_->commandBuffer || !dev_->framebuffer || !dev_->renderPass || !dev_->image || !dev_->queue)
        return false;

    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return false;

    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return false;
    const auto begin = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &begin) != VK_SUCCESS)
        return false;

    const float lclear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    const auto clear = vaml::vulkan::describe_clear_value(lclear);
    const auto rpBegin = vaml::vulkan::build_render_pass_begin(
        dev_->renderPass->render_pass(), dev_->framebuffer->framebuffer(), extent, clear,
        /*hasDepth=*/false, /*hasResolve=*/false);
    vk.vkCmdBeginRenderPass(dev_->commandBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    const auto plan = dpi::dpi_render_plan(extent.width, extent.height,
                                           static_cast<float>(extent.width),
                                           static_cast<float>(extent.height));
    const bool recorded = sceneRenderer_->record(dev_->commandBuffer, plan.mvp, plan.uiScale);
    lastScale_ = plan.uiScale;
    vk.vkCmdEndRenderPass(dev_->commandBuffer);
    if (!recorded)
        return false;

    // PRESENT_SRC -> SHADER_READ_ONLY_OPTIMAL: a SAMPLE-READY layer for the parent.
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout           = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        barrier.newLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image               = dev_->image;
        barrier.subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
        barrier.srcAccessMask       = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        vk.vkCmdPipelineBarrier(dev_->commandBuffer,
                                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0u,
                                0u, nullptr, 0u, nullptr, 1u, &barrier);
        dev_->imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return false;
    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return false;
    vk.vkQueueWaitIdle(dev_->queue);
    layerSampleReady_ = true;
    return true;
}

bool RenderTarget::composite_inputs_to_layer(const std::vector<Impl::LayerCompositeInput>& inputs,
                                             const float* clearColor)
{
    if (!dev_ || !dev_->loader_ || !dev_->renderPass || !dev_->framebuffer ||
        !dev_->commandBuffer || !dev_->queue)
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    if (!vk.has_texture_loader() || !vk.has_quad_loader() || !vk.vkCmdBindDescriptorSets ||
        !vk.vkCmdSetViewport || !vk.vkCmdSetScissor)
        return false;
    if (inputs.size() > kMaxCompositeQuads)
        return false;
    for (const auto& in : inputs)
    {
        if (!in.source)
            return false;
        if (!in.source->is_layer_sample_ready())
        {
            if (!in.source->make_layer_samplable())
                return false;
        }
    }
    if (!ensure_composite_pass())
        return false;

    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return false;
    const float W = static_cast<float>(extent.width);
    const float H = static_cast<float>(extent.height);
    const std::uint32_t N = static_cast<std::uint32_t>(inputs.size());

    // --- write N fullscreen quads into the VBO (each with its own vertex alpha) ---
    {
        auto* v = static_cast<vaml::vulkan::quad::QuadVertex*>(comp_->vboMapped);
        const float px[6] = { 0.0f, W, W, 0.0f, W, 0.0f };
        const float py[6] = { 0.0f, 0.0f, H, 0.0f, H, H };
        const float pu[6] = { 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f };
        // v inverted (see record_composite): makes each source layer an identity copy.
        const float pv[6] = { 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        for (std::uint32_t q = 0; q < N; ++q)
        {
            const std::uint32_t base = q * 6u;
            const float a = inputs[q].alpha;
            for (int i = 0; i < 6; ++i)
            {
                v[base + i].x = px[i]; v[base + i].y = py[i];
                v[base + i].u = pu[i]; v[base + i].v = pv[i];
                // Premultiplied: fold the group alpha into RGB too (see record_composite).
                v[base + i].r = a; v[base + i].g = a; v[base + i].b = a; v[base + i].a = a;
            }
        }
    }

    // --- allocate N descriptor sets + bind each source layer ---
    std::vector<VkDescriptorSet> sets(N, VK_NULL_HANDLE);
    {
        const VkDescriptorSetLayout setLayout = comp_->pipeline->descriptor_set_layout();
        std::vector<VkDescriptorSetLayout> layouts(N, setLayout);
        VkDescriptorSetAllocateInfo sai{};
        sai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sai.descriptorPool     = comp_->pool;
        sai.descriptorSetCount = N;
        sai.pSetLayouts        = layouts.data();
        if (vk.vkAllocateDescriptorSets(comp_->native, &sai, sets.data()) != VK_SUCCESS)
            return false;
        for (std::uint32_t q = 0; q < N; ++q)
        {
            VkDescriptorImageInfo info = inputs[q].source->layer_descriptor();
            VkWriteDescriptorSet w = vaml::vulkan::quad::quad_descriptor_write(
                sets[q], info, info.imageView, info.sampler);
            vk.vkUpdateDescriptorSets(dev_->native_, 1u, &w, 0u, nullptr);
        }
    }

    // --- record: begin pass (clear) -> one draw per source -> end -> barrier ---
    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return false;
    const auto cbb = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &cbb) != VK_SUCCESS)
        return false;

    const float clear[4] = {
        clearColor ? clearColor[0] : 0.0f,
        clearColor ? clearColor[1] : 0.0f,
        clearColor ? clearColor[2] : 0.0f,
        clearColor ? clearColor[3] : 0.0f,
    };
    const auto clearValue = vaml::vulkan::describe_clear_value(clear);
    const auto rpBegin = vaml::vulkan::build_render_pass_begin(
        dev_->renderPass->render_pass(), dev_->framebuffer->framebuffer(), extent, clearValue,
        /*hasDepth=*/false, /*hasResolve=*/false);
    vk.vkCmdBeginRenderPass(dev_->commandBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    const VkViewport viewport{ 0.0f, 0.0f, W, H, 0.0f, 1.0f };
    vk.vkCmdSetViewport(dev_->commandBuffer, 0u, 1u, &viewport);
    vk.vkCmdBindPipeline(dev_->commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                         comp_->pipeline->pipeline());

    const vaml::vulkan::quad::Mat4 proj =
        vaml::vulkan::quad::ui_projection(extent.width, extent.height, 1.0f);
    for (std::uint32_t q = 0; q < N; ++q)
    {
        const auto& in = inputs[q];
        const vaml::vulkan::quad::Mat4 world =
            Impl::compose_world_mat4(in.transform, in.offsetX, in.offsetY);
        const vaml::vulkan::quad::Mat4 mvp = Impl::mat4_multiply(proj, world);
        vaml::vulkan::quad::QuadUniform u{};
        u.mvp     = mvp;
        u.uiScale = 1.0f;
        vk.vkCmdPushConstants(dev_->commandBuffer, comp_->pipeline->pipeline_layout(),
                              VK_SHADER_STAGE_VERTEX_BIT, 0u,
                              static_cast<std::uint32_t>(sizeof(vaml::vulkan::quad::QuadUniform)), &u);
        const VkRect2D sc = Impl::clip_rect_to_scissor(in.clip, extent.width, extent.height);
        vk.vkCmdSetScissor(dev_->commandBuffer, 0u, 1u, &sc);
        const VkDeviceSize voff =
            static_cast<VkDeviceSize>(q) * 6u * sizeof(vaml::vulkan::quad::QuadVertex);
        vk.vkCmdBindVertexBuffers(dev_->commandBuffer, 0u, 1u, &comp_->vbo, &voff);
        vk.vkCmdBindDescriptorSets(dev_->commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                   comp_->pipeline->pipeline_layout(), 0u, 1u, &sets[q], 0u, nullptr);
        vk.vkCmdDraw(dev_->commandBuffer, 6u, 1u, 0u, 0u);
    }
    vk.vkCmdEndRenderPass(dev_->commandBuffer);

    {
        VkImageMemoryBarrier barrier{};
        barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout           = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        barrier.newLayout           = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image               = dev_->image;
        barrier.subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
        barrier.srcAccessMask       = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask       = VK_ACCESS_SHADER_READ_BIT;
        vk.vkCmdPipelineBarrier(dev_->commandBuffer,
                                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0u,
                                0u, nullptr, 0u, nullptr, 1u, &barrier);
        dev_->imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return false;
    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return false;
    vk.vkQueueWaitIdle(dev_->queue);
    layerSampleReady_ = true;
    return true;
}

bool RenderTarget::composite_many(const std::vector<Impl::LayerCompositeInput>& inputs,
                                  const float clearColor[4])
{
    return composite_inputs_to_layer(inputs, clearColor);
}

std::optional<Impl::ImageBuffer>
RenderTarget::composite_inputs(const std::vector<Impl::LayerCompositeInput>& inputs,
                               const float* clearColor)
{
    if (!composite_inputs_to_layer(inputs, clearColor))
        return std::nullopt;
    Impl::ImageBuffer out;
    if (!read_layer(out))
        return std::nullopt;
    return out;
}

bool RenderTarget::read_layer(Impl::ImageBuffer& out)
{
    if (!dev_ || !dev_->loader_ || !dev_->image || !dev_->commandBuffer ||
        !dev_->stagingBuffer || !dev_->queue)
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    const VkExtent2D extent = Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return false;
    const std::size_t outBytes = Impl::image_buffer_bytes(extent.width, extent.height);
    if (outBytes == 0u || outBytes > dev_->stagingBytes)
        return false;

    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return false;
    const auto begin = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &begin) != VK_SUCCESS)
        return false;

    if (dev_->imageLayout != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout           = dev_->imageLayout;
        barrier.newLayout           = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image               = dev_->image;
        barrier.subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u };
        barrier.srcAccessMask       = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        barrier.dstAccessMask       = VK_ACCESS_TRANSFER_READ_BIT;
        vk.vkCmdPipelineBarrier(dev_->commandBuffer,
                                VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                                VK_PIPELINE_STAGE_TRANSFER_BIT, 0u,
                                0u, nullptr, 0u, nullptr, 1u, &barrier);
        dev_->imageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    }
    const auto region = Impl::offscreen_copy_region(extent.width, extent.height, 0u, 0u);
    vk.vkCmdCopyImageToBuffer(dev_->commandBuffer, dev_->image,
                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dev_->stagingBuffer, 1u, &region);
    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return false;
    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return false;
    vk.vkQueueWaitIdle(dev_->queue);

    Impl::image_buffer_ensure_capacity(out, extent.width, extent.height);
    void* mapped = nullptr;
    if (vk.vkMapMemory(dev_->native_, dev_->stagingMemory, 0u, dev_->stagingBytes, 0u, &mapped) != VK_SUCCESS)
        return false;
    std::memcpy(out.bgra.data(), static_cast<const std::uint8_t*>(mapped), outBytes);
    vk.vkUnmapMemory(dev_->native_, dev_->stagingMemory);
    layerSampleReady_ = false;
    return true;
}

std::unique_ptr<RenderTarget> RenderTarget::spawn_layer()
{
    if (!ctx_.loader || !ctx_.device)
        return nullptr;
    RenderTargetOptions o = ctx_;
    o.logicalW   = logicalW_;
    o.logicalH   = logicalH_;
    o.bufferCapW = bufferCapW_;
    o.bufferCapH = bufferCapH_;
    o.on_resize  = nullptr;
    return RenderTarget::create(o);
}

std::unique_ptr<RenderTarget>
RenderTarget::build_composition_layer(const vaml::vulkan::ui::CompositeNode& node)
{
    auto merged = spawn_layer();
    if (!merged)
        return nullptr;

    std::vector<Impl::LayerCompositeInput> inputs;
    std::vector<std::unique_ptr<RenderTarget>> holders;

    // The node's OWN content -> its private layer (local alpha, local coords). NO
    // transform/offset here: it is already in the node's LOCAL space, and the node's
    // transform+offset are applied when THIS merged layer is composited by the parent.
    if (!node.items.empty())
    {
        auto own = spawn_layer();
        if (!own)
            return nullptr;
        if (!own->set_items(node.items) || !own->render_layer())
            return nullptr;
        Impl::LayerCompositeInput in;
        in.source = own.get();
        in.alpha  = 1.0f;   // local alpha is already baked into the items
        inputs.push_back(in);
        holders.push_back(std::move(own));
    }

    // Each CHILD subtree -> its layer, composited ON TOP (content-behind-children) with
    // the child node's transform/offset/clip/alpha.
    for (const auto& child : node.children)
    {
        auto cl = build_composition_layer(child);
        if (!cl)
            return nullptr;
        Impl::LayerCompositeInput in;
        in.source    = cl.get();
        in.transform = child.transform;
        in.offsetX   = child.offsetX;
        in.offsetY   = child.offsetY;
        in.alpha     = static_cast<float>(child.alpha);
        if (child.clipActive)
        {
            in.clip.active = true;
            in.clip.x = child.clipX; in.clip.y = child.clipY;
            in.clip.w = child.clipW; in.clip.h = child.clipH;
        }
        if (child.scrollClipActive)
        {
            Impl::ClipRect sc;
            sc.active = true;
            sc.x = child.scX; sc.y = child.scY; sc.w = child.scW; sc.h = child.scH;
            in.clip = Impl::clip_rect_intersect(in.clip, sc);
        }
        inputs.push_back(in);
        holders.push_back(std::move(cl));
    }

    if (!merged->composite_many(inputs, nullptr))
        return nullptr;
    return merged;
}

std::optional<Impl::ImageBuffer>
RenderTarget::composite_tree_from(const vaml::vulkan::ui::CompositeNode& root,
                                  const float clearColor[4])
{
    auto rootLayer = build_composition_layer(root);
    if (!rootLayer)
        return std::nullopt;

    // Apply the ROOT's own node properties (alpha/transform/offset/clip) as the whole
    // flattened tree is composited onto THIS target.
    Impl::LayerCompositeInput in;
    in.source    = rootLayer.get();
    in.transform = root.transform;
    in.offsetX   = root.offsetX;
    in.offsetY   = root.offsetY;
    in.alpha     = static_cast<float>(root.alpha);
    if (root.clipActive)
    {
        in.clip.active = true;
        in.clip.x = root.clipX; in.clip.y = root.clipY;
        in.clip.w = root.clipW; in.clip.h = root.clipH;
    }
    if (root.scrollClipActive)
    {
        Impl::ClipRect sc;
        sc.active = true;
        sc.x = root.scX; sc.y = root.scY; sc.w = root.scW; sc.h = root.scH;
        in.clip = Impl::clip_rect_intersect(in.clip, sc);
    }
    return composite_inputs({ in }, clearColor);
}

// ---------------------------------------------------------------------------
// S1591 (Stage 3.5) — the WINDOW-present composite substrate.
//
// The offscreen sink already owns the faithful per-visual group composite
// (composite_tree_from). The window present path adopts the SAME composite and
// then BLITS the single composited layer into the swapchain pass — replacing the
// flat per-primitive `SceneRenderer::record` fold (double-darkening) with ONE
// group-composited image. The two primitives below are the bridge:
//   * composite_tree_to_layer — the GPU→GPU (no readback) composite, leaving the
//     layer sample-ready.
//   * blit_layer — draw that layer fullscreen into the caller's active pass.
// Both are DEVICE-testable against an external (swapchain-like) render pass +
// framebuffer, so the present path is proven on hardware without a live window.
// ---------------------------------------------------------------------------

struct RenderTarget::PresentOwner
{
    const vaml::vulkan::VulkanLoader* loader = nullptr;
    VkDevice                          native = VK_NULL_HANDLE;
    VkRenderPass                      builtFor = VK_NULL_HANDLE;  // external pass it was built over
    VkFormat                          colorFormat = VK_FORMAT_UNDEFINED;
    VkSampleCountFlagBits             samples = VK_SAMPLE_COUNT_1_BIT;
    bool                              hasDepth = false;

    std::unique_ptr<vaml::vulkan::ShaderModule>       vs;
    std::unique_ptr<vaml::vulkan::ShaderModule>       fs;
    std::unique_ptr<vaml::vulkan::quad::QuadPipeline> pipeline;
    VkDescriptorPool                                  pool = VK_NULL_HANDLE;

    ~PresentOwner()
    {
        if (!loader || !native)
            return;
        if (pool)
            loader->vkDestroyDescriptorPool(native, pool, nullptr);
        pool = VK_NULL_HANDLE;
        pipeline.reset();
        fs.reset();
        vs.reset();
    }
};

bool RenderTarget::ensure_present_pass(VkRenderPass renderPass, VkFormat colorFormat,
                                       bool hasDepth, VkSampleCountFlagBits samples)
{
    if (!dev_ || !dev_->loader_ || renderPass == VK_NULL_HANDLE)
        return false;
    if (present_ && present_->builtFor == renderPass && present_->colorFormat == colorFormat &&
        present_->samples == samples && present_->hasDepth == hasDepth)
        return true;

    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    present_.reset();
    auto p = std::make_unique<PresentOwner>();
    p->loader      = dev_->loader_;
    p->native      = dev_->native_;
    p->builtFor    = renderPass;
    p->colorFormat = colorFormat;
    p->samples     = samples;
    p->hasDepth    = hasDepth;

    p->vs = vaml::vulkan::ShaderModule::create(vk, *dev_->device_, vaml::vulkan::quad_vertex_spirv());
    p->fs = vaml::vulkan::ShaderModule::create(vk, *dev_->device_, vaml::vulkan::quad_fragment_spirv());
    if (!p->vs || !p->fs)
        return false;

    vaml::vulkan::quad::QuadPipelineSpec spec{};
    spec.renderPass     = renderPass;
    spec.colorFormat    = colorFormat;
    spec.hasDepth       = hasDepth;
    spec.sampleCount    = samples;
    spec.extent         = dev_->capacity;   // a nominal extent; the caller sets the real viewport dynamically
    spec.vertexModule   = p->vs->shader_module();
    spec.fragmentModule = p->fs->shader_module();
    // Premultiplied-alpha over: the composite layer stores premultiplied color, so
    // the group alpha composes correctly against the window framebuffer (the same
    // blend mode the offscreen composite uses).
    spec.blendMode      = vaml::vulkan::quad::QuadBlendMode::Premultiplied;
    p->pipeline = vaml::vulkan::quad::QuadPipeline::create(vk, *dev_->device_, spec);
    if (!p->pipeline)
        return false;

    // The descriptor pool for the per-blit combined-image-sampler set (bounded
    // allocations across the target's lifetime; never freed individually).
    VkDescriptorPoolSize psz{};
    psz.type            = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    psz.descriptorCount = 8u;
    VkDescriptorPoolCreateInfo pci{};
    pci.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pci.maxSets       = 8u;
    pci.poolSizeCount = 1u;
    pci.pPoolSizes    = &psz;
    if (vk.vkCreateDescriptorPool(p->native, &pci, nullptr, &p->pool) != VK_SUCCESS)
        return false;

    present_ = std::move(p);
    return true;
}

bool RenderTarget::composite_tree_to_layer(const vaml::vulkan::ui::CompositeNode& root,
                                           const float* clearColor)
{
    if (!dev_)
        return false;

    // Build the recursive per-visual layer tree for `root` (each node its OWN layer,
    // children composited on top) — identical math to composite_tree_from, but the
    // FINAL root composite lands on THIS target's image with NO CPU readback.
    auto rootLayer = build_composition_layer(root);
    if (!rootLayer)
        return false;

    Impl::LayerCompositeInput in;
    in.source    = rootLayer.get();
    in.transform = root.transform;
    in.offsetX   = root.offsetX;
    in.offsetY   = root.offsetY;
    in.alpha     = static_cast<float>(root.alpha);
    if (root.clipActive)
    {
        in.clip.active = true;
        in.clip.x = root.clipX; in.clip.y = root.clipY;
        in.clip.w = root.clipW; in.clip.h = root.clipH;
    }
    if (root.scrollClipActive)
    {
        Impl::ClipRect sc;
        sc.active = true;
        sc.x = root.scX; sc.y = root.scY; sc.w = root.scW; sc.h = root.scH;
        in.clip = Impl::clip_rect_intersect(in.clip, sc);
    }
    // GPU→GPU: composite_inputs_to_layer leaves THIS image SHADER_READ_ONLY + sample-
    // ready (no readback) — ready for blit_layer.
    return composite_inputs_to_layer({ in }, clearColor);
}

bool RenderTarget::blit_selfcheck(const vaml::vulkan::ui::CompositeNode& root,
                                  const float* clearColor)
{
    if (!dev_ || !dev_->loader_ || !dev_->renderPass || !dev_->framebuffer ||
        !dev_->commandBuffer || !dev_->queue)
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;

    // (1) composite the tree into a SPAWNED source layer (GPU, no readback).
    auto src = spawn_layer();
    if (!src)
        return false;
    if (!src->composite_tree_to_layer(root, clearColor))
        return false;

    const VkExtent2D extent =
        Impl::offscreen_extent_at(logicalW_, logicalH_, bufferCapW_, bufferCapH_);
    if (extent.width == 0u || extent.height == 0u)
        return false;
    const float W = static_cast<float>(extent.width);
    const float H = static_cast<float>(extent.height);

    // (2) blit src's sample-ready layer into THIS target's OWN render pass - the EXACT
    //     window-present blit, but onto an offscreen framebuffer so the result is
    //     device-checkable without a live window. Dest clear = transparent so the
    //     premultiplied src layer copies through as an identity.
    if (vk.vkResetCommandBuffer(dev_->commandBuffer, 0u) != VK_SUCCESS)
        return false;
    const auto cbb = vaml::vulkan::describe_command_buffer_begin();
    if (vk.vkBeginCommandBuffer(dev_->commandBuffer, &cbb) != VK_SUCCESS)
        return false;
    const float clearDest[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    const auto clearValue = vaml::vulkan::describe_clear_value(clearDest);
    const auto rpBegin = vaml::vulkan::build_render_pass_begin(
        dev_->renderPass->render_pass(), dev_->framebuffer->framebuffer(), extent, clearValue,
        /*hasDepth=*/false, /*hasResolve=*/false);
    vk.vkCmdBeginRenderPass(dev_->commandBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    const vaml::vulkan::quad::Mat4 mvp =
        vaml::vulkan::quad::ui_projection(extent.width, extent.height, 1.0f);
    const bool blitted = src->blit_layer(
        dev_->commandBuffer, dev_->renderPass->render_pass(), dev_->colorFormat,
        W, H, extent, /*hasDepth=*/false, VK_SAMPLE_COUNT_1_BIT, mvp, 1.0f);

    vk.vkCmdEndRenderPass(dev_->commandBuffer);
    // The offscreen pass's final layout is PRESENT_SRC_KHR (the composite path relies
    // on this); record it so read_layer()'s barrier starts from the right layout.
    dev_->imageLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    if (vk.vkEndCommandBuffer(dev_->commandBuffer) != VK_SUCCESS)
        return false;
    VkSubmitInfo si{};
    si.sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers    = &dev_->commandBuffer;
    if (vk.vkQueueSubmit(dev_->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS)
        return false;
    vk.vkQueueWaitIdle(dev_->queue);
    return blitted;
}

bool RenderTarget::blit_layer(VkCommandBuffer cmd, VkRenderPass renderPass, VkFormat colorFormat,
                              float logicalW, float logicalH, const VkExtent2D& viewportExtent,
                              bool hasDepth, VkSampleCountFlagBits samples,
                              const vaml::vulkan::quad::Mat4& mvp, float alpha)
{
    if (!dev_ || !dev_->loader_ || !cmd || renderPass == VK_NULL_HANDLE)
        return false;
    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
    if (!vk.has_texture_loader() || !vk.has_quad_loader() || !vk.vkCmdBindDescriptorSets ||
        !vk.vkCmdSetViewport || !vk.vkCmdSetScissor)
        return false;
    // The layer must be sample-ready (composite_tree_to_layer / make_layer_samplable).
    if (!is_layer_sample_ready())
    {
        if (!make_layer_samplable())
            return false;
    }
    if (logicalW <= 0.0f || logicalH <= 0.0f || viewportExtent.width == 0u || viewportExtent.height == 0u)
        return false;
    if (!ensure_present_pass(renderPass, colorFormat, hasDepth, samples))
        return false;
    // The composite pass (for the VBO) must exist — composite_tree_to_layer built it.
    if (!comp_ || !comp_->vbo || !comp_->vboMapped)
        return false;

    // Write the fullscreen quad (6 verts) into the shared VBO in LOGICAL px [0,LW]x
    // [0,LH]; `mvp` projects it to full NDC, the viewport scales NDC→physical.
    {
        auto* v = static_cast<vaml::vulkan::quad::QuadVertex*>(comp_->vboMapped);
        const float px[6] = { 0.0f, logicalW, logicalW, 0.0f, logicalW, 0.0f };
        const float py[6] = { 0.0f, 0.0f, logicalH, 0.0f, logicalH, logicalH };
        const float pu[6] = { 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f };
        // v inverted: the projection places world y=0 at the framebuffer's LAST row,
        // so v is inverted to make the blit an identity copy (source row r -> dest r).
        const float pv[6] = { 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        for (int i = 0; i < 6; ++i)
        {
            v[i].x = px[i]; v[i].y = py[i];
            v[i].u = pu[i]; v[i].v = pv[i];
            v[i].r = alpha; v[i].g = alpha; v[i].b = alpha; v[i].a = alpha;
        }
    }

    // A fresh descriptor set bound to THIS layer's texture, from the present pool.
    VkDescriptorSet drawSet = VK_NULL_HANDLE;
    {
        const VkDescriptorSetLayout setLayout = present_->pipeline->descriptor_set_layout();
        VkDescriptorSetAllocateInfo sai{};
        sai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        sai.descriptorPool     = present_->pool;
        sai.descriptorSetCount = 1u;
        sai.pSetLayouts        = &setLayout;
        if (vk.vkAllocateDescriptorSets(present_->native, &sai, &drawSet) != VK_SUCCESS)
            return false;
        VkDescriptorImageInfo info = layer_descriptor();
        VkWriteDescriptorSet w = vaml::vulkan::quad::quad_descriptor_write(
            drawSet, info, info.imageView, info.sampler);
        vk.vkUpdateDescriptorSets(dev_->native_, 1u, &w, 0u, nullptr);
    }

    // Viewport/scissor = PHYSICAL framebuffer (the caller's acquired frame).
    const VkViewport viewport{ 0.0f, 0.0f,
                               static_cast<float>(viewportExtent.width),
                               static_cast<float>(viewportExtent.height), 0.0f, 1.0f };
    vk.vkCmdSetViewport(cmd, 0u, 1u, &viewport);
    const VkRect2D scissor{ { 0, 0 }, { viewportExtent.width, viewportExtent.height } };
    vk.vkCmdSetScissor(cmd, 0u, 1u, &scissor);

    vk.vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, present_->pipeline->pipeline());
    const VkDescriptorSet set = drawSet;
    vk.vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                               present_->pipeline->pipeline_layout(), 0u, 1u, &set, 0u, nullptr);
    const VkDeviceSize offset = 0u;
    vk.vkCmdBindVertexBuffers(cmd, 0u, 1u, &comp_->vbo, &offset);

    vaml::vulkan::quad::QuadUniform u{};
    u.mvp     = mvp;
    u.uiScale = 1.0f;
    vk.vkCmdPushConstants(cmd, present_->pipeline->pipeline_layout(),
                          VK_SHADER_STAGE_VERTEX_BIT, 0u,
                          static_cast<std::uint32_t>(sizeof(vaml::vulkan::quad::QuadUniform)), &u);
    vk.vkCmdDraw(cmd, 6u, 1u, 0u, 0u);
    return true;
}

bool RenderTarget::set_root(vaml::UIElement* root) noexcept
{
    root_ = root;
    dirty_ = true;  // a new root is never arranged yet -> a re-encode is pending
    return root != nullptr;
}

void RenderTarget::set_frame_size(std::uint32_t width, std::uint32_t height) noexcept
{
    logicalW_ = width;
    logicalH_ = height;
    dirty_ = true;
}

void RenderTarget::set_visual_of(
    std::function<vaml::vulkan::ui::ElementVisual(const vaml::UIElement&)> visualOf)
{
    visualOf_ = std::move(visualOf);
    dirty_ = true;
}

bool RenderTarget::invalidate()
{
    if (!root_ || !sceneRenderer_ || !logicalW_ || !logicalH_)
        return false;

    // Measure/Arrange the attached core tree at the logical frame size (the
    // S123/S124 final_rects the encoder reads). S843: drive through the PUBLIC
    // UIElement::UpdateLayout() entry (the HOST-frame form) — measure the topmost
    // root at an unbounded height and arrange it into the logical frame slot;
    // topmost-first queue drain, no-op when clean.
    root_->UpdateLayout(
        vaml::Size{ static_cast<float>(logicalW_), vaml::Size::Infinite().height },
        vaml::Rect{ 0.0f, 0.0f, static_cast<float>(logicalW_), static_cast<float>(logicalH_) });

    // S1591 (Stage 3.2→3.4) — build the faithful WPF composition-node TREE from the
    // arranged core tree (`build_composition_tree`): one `CompositeNode` per Visual
    // carrying its OWN local VisualOpacity/transform/clip/offset/scrollClip + the
    // remaining node properties, children nested in z-order. render_to() composites
    // this via `composite_tree_from` — the per-visual group composite is the SOLE
    // runtime authority of the offscreen sink (the reference `composite_tree` adopted
    // as the real sink), NOT the flat per-primitive encode. A translucent overlapping
    // group therefore blends its primitives together FIRST and applies alpha ONCE
    // (no double-darkening). The old flat `encode_visual_tree` (per-primitive fold)
    // is NO LONGER the offscreen authority.
    const auto seam = visualOf_ ? visualOf_ : default_visual_of();
    tree_ = vaml::vulkan::ui::build_composition_tree(*root_, seam);
    dirty_ = true;  // a re-composite is pending for the next render_to
    return true;
}

void RenderTarget::resize(std::uint32_t width, std::uint32_t height)
{
    logicalW_ = width;
    logicalH_ = height;
    dirty_ = true;

    // The RESIZE-BUFFER policy: within capacity -> reuse the single oversized buffer
    // (recompute extent + copy region, NO image/framebuffer churn). Exceed capacity ->
    // grow ONCE + fire the external-app on_resize callback (the driver's model).
    const bool mustGrow = Impl::resize_buffer_decision(bufferCapW_, bufferCapH_, width, height);
    if (mustGrow)
    {
        const std::uint32_t newCapW = std::max(bufferCapW_, width);
        const std::uint32_t newCapH = std::max(bufferCapH_, height);
        if (dev_)
        {
            // Recreate the single oversized offscreen image at the new capacity (the
            // ONLY churn — this exceed-capacity grow). The command pool + staging buffer
            // are retained (recreate_image_target rebuilds the image/pass/framebuffer only).
            const VkRenderPass rp = recreate_image_target(*dev_, { newCapW, newCapH });
            if (rp != VK_NULL_HANDLE)
            {
                renderPass_ = rp;
                // Grow the staging buffer to the new capacity if needed.
                const std::size_t need = static_cast<std::size_t>(newCapW) * newCapH * 4u;
                if (need > dev_->stagingBytes)
                {
                    const vaml::vulkan::VulkanLoader& vk = *dev_->loader_;
                    if (dev_->stagingBuffer)
                    {
                        vk.vkDestroyBuffer(dev_->native_, dev_->stagingBuffer, nullptr);
                        dev_->stagingBuffer = VK_NULL_HANDLE;
                    }
                    if (dev_->stagingMemory)
                    {
                        vk.vkFreeMemory(dev_->native_, dev_->stagingMemory, nullptr);
                        dev_->stagingMemory = VK_NULL_HANDLE;
                    }
                    VkBufferCreateInfo bci{};
                    bci.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                    bci.size        = static_cast<VkDeviceSize>(need);
                    bci.usage       = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
                    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
                    if (vk.vkCreateBuffer(dev_->native_, &bci, nullptr, &dev_->stagingBuffer) != VK_SUCCESS)
                        return;
                    VkMemoryRequirements mr{};
                    vk.vkGetBufferMemoryRequirements(dev_->native_, dev_->stagingBuffer, &mr);
                    const auto mp = memory_properties(vk, dev_->physical_);
                    std::uint32_t memIndex = find_memory_type(
                        mp, mr.memoryTypeBits,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                    if (memIndex == UINT32_MAX)
                        memIndex = find_memory_type(mp, mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
                    if (memIndex == UINT32_MAX)
                        return;
                    VkMemoryAllocateInfo mai{};
                    mai.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                    mai.allocationSize  = mr.size;
                    mai.memoryTypeIndex = memIndex;
                    if (vk.vkAllocateMemory(dev_->native_, &mai, nullptr, &dev_->stagingMemory) != VK_SUCCESS)
                        return;
                    if (vk.vkBindBufferMemory(dev_->native_, dev_->stagingBuffer, dev_->stagingMemory, 0u) != VK_SUCCESS)
                        return;
                    dev_->stagingBytes = need;
                }
                bufferCapW_ = newCapW;
                bufferCapH_ = newCapH;
            }
        }
        else
        {
            bufferCapW_ = newCapW;
            bufferCapH_ = newCapH;
        }
        // The external-app on_resize callback (the driver's model — the app re-sizes its
        // oversized CPU ImageBuffer if it wants).
        if (onResize_)
            onResize_(width, height);
    }
    // (within-capacity resize: no device churn — the next render_to recomputes the
    // extent + copy region only)
}

bool RenderTarget::render_to(Impl::ImageBuffer& out)
{
    if (!dev_ || !sceneRenderer_ || !tree_)
        return false;

    // S1591 (Stage 3.2->3.4) — composite the faithful composition-node TREE onto THIS
    // offscreen target via `composite_tree_from` (per-visual layers + group alpha),
    // then read it back. This is the SOLE offscreen render authority: the flat
    // per-primitive encode is NOT consulted (no coexistence). The clear is transparent
    // black (the WPF composition target's initial state). composite_tree_from builds
    // the tree's layers, composites them onto THIS image, and read_layer copies the
    // result into `out` — the ACTUAL GPU-emitted BGRA bytes S641 consumes.
    const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    auto img = composite_tree_from(*tree_, clear);
    if (!img)
        return false;

    Impl::image_buffer_ensure_capacity(out, img->width, img->height);
    std::memcpy(out.bgra.data(), img->bgra.data(), img->bgra.size());
    out.width  = img->width;
    out.height = img->height;

    dirty_ = false;
    layerSampleReady_ = false;  // the readback leaves the layer in TRANSFER_SRC
    return true;
}

std::optional<Impl::ImageBuffer> RenderTarget::render()
{
    // Allocate + hand back the ACTUAL GPU-emitted BGRA bytes (the tree composite).
    Impl::ImageBuffer buf;
    if (!render_to(buf))
        return std::nullopt;
    return buf;
}

} // namespace vaml::presentation
