// vaml_pch_vulkan.hpp — shared precompiled-header root, VULKAN TIER.
//
// core tier + every public vulkan-layer header (40). Consumers: vaml-vulkan,
// vaml-vulkan-tests, vaml-wsi-resize, vaml-wsi-appshell.
//
// Include-path justification: vaml-vulkan PUBLIC-links vaml-core (plus
// vaml::glfw / vaml::vulkan / vaml::vma / vaml::image), so the core tier and the
// vendored Vulkan/GLFW/VMA headers are both resolvable here.
//
// WARNING SUPPRESSION: the vendored third-party roots are exposed as SYSTEM
// include dirs by the Find* modules, so <vulkan/vulkan.hpp>, <GLFW/glfw3.h> and
// <vk_mem_alloc.h> are exempt from /W4 /WX and -Wall -Wextra -Wpedantic -Werror.
// That is what makes it safe to put them behind the strict bar in a PCH at all —
// if a third-party warning ever shows up here, the SYSTEM routing regressed, so
// fix the routing rather than dropping the header.
//
// ADR-011: this is the ONLY tier that may reach Vulkan/GLFW. It must never be
// used by a CORE-layer target (vaml_validate_layer_rules enforces the same rule
// for link edges; this module enforces it for the PCH edge).
#ifndef VAML_PCH_VULKAN_HPP
#define VAML_PCH_VULKAN_HPP

#include "vaml_pch_core.hpp"

// --- vulkan export surface --------------------------------------------------
#include <vaml/vulkan/export.h>
#include <vaml/vulkan/version.h>

// --- device / instance / surface -------------------------------------------
#include <vaml/vulkan/Vulkan.h>
#include <vaml/vulkan/VulkanInstance.h>
#include <vaml/vulkan/VulkanLoader.h>
#include <vaml/vulkan/VulkanSurface.h>
#include <vaml/vulkan/Device.h>
#include <vaml/vulkan/PlatformWindow.h>
#include <vaml/vulkan/QueueFamilySelection.h>
#include <vaml/vulkan/gpu/BestGpuSelection.h>

// --- swapchain / pass / pipeline / sync ------------------------------------
#include <vaml/vulkan/Swapchain.h>
#include <vaml/vulkan/SwapchainState.h>
#include <vaml/vulkan/RenderPass.h>
#include <vaml/vulkan/Framebuffer.h>
#include <vaml/vulkan/MsaaTarget.h>
#include <vaml/vulkan/Pipeline.h>
#include <vaml/vulkan/ShaderModule.h>
#include <vaml/vulkan/CommandBuffer.h>
#include <vaml/vulkan/FrameSync.h>

// --- quad / texture / atlas -------------------------------------------------
#include <vaml/vulkan/quad/QuadVertex.h>
#include <vaml/vulkan/quad/QuadTexture.h>
#include <vaml/vulkan/quad/QuadPipeline.h>
#include <vaml/vulkan/quad/QuadScene.h>
#include <vaml/vulkan/quad/TextureAtlas.h>

// --- font / icon / image / vector ------------------------------------------
#include <vaml/vulkan/font/FontAtlas.h>
#include <vaml/vulkan/font/SdfAtlas.h>
#include <vaml/vulkan/icon/IconAtlas.h>
#include <vaml/vulkan/icon/IconBestFit.h>
#include <vaml/vulkan/icon/IconGlyphPlan.h>
#include <vaml/vulkan/icon/IconPipeline.h>
#include <vaml/vulkan/icon/ImageGlyphPlan.h>
#include <vaml/vulkan/vector/VectorRaster.h>

// --- ui scene / encoder / renderer -----------------------------------------
#include <vaml/vulkan/ui/UiScene.h>
#include <vaml/vulkan/ui/UiSceneEncoder.h>
#include <vaml/vulkan/ui/UiPipeline.h>
#include <vaml/vulkan/ui/SceneRenderer.h>
#include <vaml/vulkan/ui/MarshalledScene.h>
#include <vaml/vulkan/ui/RetainedBufferPool.h>
#include <vaml/vulkan/ui/TextGlyphPlan.h>

// --- 3d ---------------------------------------------------------------------
#include <vaml/vulkan/media3d/Media3DRaster.h>

#endif // VAML_PCH_VULKAN_HPP
