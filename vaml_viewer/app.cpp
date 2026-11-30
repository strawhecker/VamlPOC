// vaml_viewer — the shared "soup-to-nuts" render host implementation (S222).
//
// Owns the whole Vulkan stack + `VamlRenderer::create_device` behind one owner and
// runs the change-driven loop until the window closes. Mirror the S177 WSIResize
// harness — the proven live-stack construction precedent (instance -> surface ->
// best-gpu -> device -> swapchain-negotiate -> render pass -> Presenter) — and the
// S212 vertical-slice host. See app.h for the split + the LIFETIMES contract +
// the NO-GAP + the S222 scope.

#include "app.h"
#include "drop_reopen.h"  // S223: is_vaml_drop / drop_choice (the pure drop-decision seams)
#include "app_shell.h"    // S440: run_app_shell_plan + AppShellPlanResult (the app-shell load seam)
#include "app_shell_binding.h" // S443/S445: run_app_shell_binding_plan + AppShellBindingPlanResult (the interactive shell)
#include "app_shell_compiled.h" // S444: AppShellCompiledPlanResult (the compiled app-shell load seam)
#include "viewer_seed_context.h" // S11q: run_viewer_seed_plan (the SEED-context reload — bound-but-data-empty docs render)

#include <vaml/core/UIElement.h>        // vaml::UIElement (the REAL visual tree root)
#include <vaml/vulkan/VulkanSurface.h>
#include <vaml/vulkan/gpu/BestGpuSelection.h>
#include <vaml/vulkan/QueueFamilySelection.h>
#include <vaml/vulkan/Swapchain.h>
#include <vaml/vulkan/ui/SceneRenderer.h>   // ui::SceneRenderer alias (S210)
#include <vaml/vulkan/ui/TextGlyphPlan.h>   // S409_1: build_text_glyph_items (REAL per-glyph atlas text quads)
#include <vaml/core/TextLayout.h>          // S409_1: text_layout_plan (the wrapped layout at render size)

#include <chrono>
#include <cmath>       // S224: std::exp (the wheel->zoom factor)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <optional>
#include <sstream>
#include <utility>

#include "vaml/core/PropertyCodec.h"
namespace vaml::viewer {

namespace {

// S256 — reads a file's text for the binding-reload seam (run_viewer_binding_plan
// consumes text, not a tree). Empty string on any read failure (the caller keeps
// the last-good tree + reports; never blank). Plain ifstream RAII, no external
// dependency (mirrors the load_file seam's FILE I/O precedent).
std::string read_file_text(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
        return std::string();
    std::ostringstream ss;
    ss << in.rdbuf();
    return in.bad() ? std::string() : ss.str();
}

} // namespace

// ---------------------------------------------------------------------------
// Pure decision seams (headless-testable)
// ---------------------------------------------------------------------------

const std::vector<std::string>& viewer_stack_steps() noexcept
{
    // The S222 stack build order — the LIFETIMES contract serialized. Each step's
    // borrowed handles outlive the next owner; the owners are destroyed in REVERSE
    // (a stack), so the VamlRenderer (the LAST step) is destroyed FIRST.
    static const std::vector<std::string> steps = {
        "Loader",    // runtime entry points (process-lifetime)
        "Instance",  // on the loader
        "Surface",   // on the instance + window (window outlives it)
        "Gpu",       // best present-capable physical device (S163)
        "Device",    // logical device + graphics queue
        "RenderPass",// the S165 color(+depth) pass
        "Pipelines", // the S205 shared-layout UiPipelines (Solid/SDF/Border)
        "Atlas",     // the S202 TextureAtlas
        "Font",      // the S203 FontAtlas
        "Sdf",       // the S204 SdfAtlas
        "UiSceneSpec", // the S206 spec (shared layout + 3 pipelines + atlas)
        "Host",      // VamlRenderer::create_device (borrows every handle above)
    };
    return steps;
}

const char* viewer_step_name(std::size_t i) noexcept
{
    const auto& steps = viewer_stack_steps();
    return (i < steps.size()) ? steps[i].c_str() : "(out of range)";
}

bool viewer_setup_ready(bool hasSwapchainLoader,
                        bool hasCommandLoader,
                        VkRenderPass renderPass,
                        VkFormat colorFormat,
                        VkImageView atlasView,
                        VkSampler atlasSampler) noexcept
{
    // The S222 front-door gate, recomposing the S173/S200/S206 gates into ONE
    // check the live create() runs FIRST:
    //   (1) the S173 presenter-lifetime gate (swapchain + command loaders + a
    //       real render pass — the Presenter + VamlRenderer borrow them),
    //   (2) the S200 SRGB pairing (the swapchain color format must be SRGB for
    //       the UiScene + UiPipeline color attachment),
    //   (3) the S206 atlas contract (the SDF atlas view + sampler the shared
    //       set-0-binding-0 descriptor samples must be non-null).
    if (!vaml::presentation::presenter_lifetimes_ok(hasSwapchainLoader, hasCommandLoader, renderPass))
        return false;
    if (renderPass == VK_NULL_HANDLE || !vaml::vulkan::quad::is_srgb_format(colorFormat))
        return false;
    return atlasView != VK_NULL_HANDLE && atlasSampler != VK_NULL_HANDLE;
}

// ---------------------------------------------------------------------------
// The REAL owner
// ---------------------------------------------------------------------------

// The change-driven loop body: forwards to the host's tick. Returns the frame
// slot drained, or nullopt when nothing was drawn (idle/park).
static std::optional<std::uint32_t> tick_host(vaml::presentation::VamlRenderer& host,
                                              bool invalidated, bool tickDue)
{
    return host.tick(invalidated, tickDue);
}

ViewerApp::ViewerApp() = default;
ViewerApp::ViewerApp(ViewerApp&&) noexcept = default;
ViewerApp& ViewerApp::operator=(ViewerApp&&) noexcept = default;
ViewerApp::~ViewerApp() = default;

std::unique_ptr<ViewerApp>
ViewerApp::create(const ViewerAppConfig& config, vaml::LoadResult load)
{
    // The loaded root must be a real UIElement (the core visual tree) to render.
    if (!load.ok || !load.root)
        return nullptr;  // no root -> nothing renderable yet
    auto* uiRoot = dynamic_cast<vaml::UIElement*>(load.root.get());
    if (!uiRoot)
        return nullptr;  // the root is not a UIElement -> nothing renderable yet

    // S293 refactor: the text-open delegates to the shared stack-builder (with
    // no compiled reader — this is the S2 text path).
    return create_impl(config, std::move(load.root), uiRoot, nullptr);
}

std::unique_ptr<ViewerApp>
ViewerApp::create_compiled(const ViewerAppConfig& config, vaml::viewer::CompiledOpenResult compiled)
{
    // The compiled open must be ok + own a real UIElement root. The S7 reader's
    // decoded tree borrows its non-root objects via parent links, so the app
    // RETAINS the VBamlReader (compiled.reader) across its lifetime.
    if (!compiled.ok || !compiled.root)
        return nullptr;
    auto* uiRoot = dynamic_cast<vaml::UIElement*>(compiled.root.get());
    if (!uiRoot)
        return nullptr;

    // S440 hand-off (plain compiled FIX — the splash-all-black root cause on
    // the compiled-open viewer path): `load_compiled_file` yields the root but
    // leaves its decoded children in the retained S7 reader's owned set. The
    // viewer's compiled path must conclude the S440 finalize so the rendered
    // tree carries its declared children (mirrors what the S444 app-shell
    // seam does in its own finalize_compiled_app_shell). The reader is retained
    // afterward, so the transferred subtree stays alive for the app's lifetime.
    if (compiled.reader)
    {
        (void)compiled.reader->finalize_visual_tree();
    }

    return create_impl(config, std::move(compiled.root), uiRoot, std::move(compiled.reader));
}

std::unique_ptr<ViewerApp>
ViewerApp::create_app_shell(const ViewerAppConfig& config)
{
    // S440/S443/S445 — the `--app` launch path (the Sprint 11 v1 app). Load the
    // in-repo app-shell through the S443/S445 BINDING PLAN (the RETAINED VamlReader
    // + the S252 {Binding}/{Command} + the S322 Click wiring + the S440
    // finalize_visual_tree hand-off that RENDERS the declared shell children), so
    // the LIVE window carries the FULL interactive vertical slice — click → routed
    // ClickEvent → the app-owned OnClick handler → the VM RunCommand → the {Binding
    // Status} one-way repaint; the TextBox.Text two-way write-back; the S445
    // SliderValue two-way wire; the S445 app-owned CheckBox↔VM wire. The bound VM
    // (a shared_ptr) is retained by the plan result; the reader + VM stay armed for
    // the app's lifetime. The compiled-release app-shell path stays on the S7
    // reader via create_compiled_app_shell (S444).
    vaml::viewer::AppShellBindingPlanResult plan = vaml::viewer::run_app_shell_binding_plan();
    if (!plan.ok || !plan.root)
    {
        // Report the structured reason (never silent) — a shell failure means the
        // app cannot render its authored UI.
        std::fprintf(stderr, "vaml_viewer: app-shell failed to load: %s\n",
                     plan.detail.empty() ? "no root" : plan.detail.c_str());
        return nullptr;
    }
    auto* uiRoot = dynamic_cast<vaml::UIElement*>(plan.root.get());
    if (!uiRoot)
    {
        std::fprintf(stderr, "vaml_viewer: app-shell root is not a UIElement (cannot render)\n");
        return nullptr;
    }

    std::unique_ptr<ViewerApp> app = create_impl(config, std::move(plan.root), uiRoot, nullptr);
    if (app)
    {
        // Retain the app-shell reader (keeps the finalized visual tree + the S443/
        // S445 {Binding}/{Command} + checkbox wiring armed for the app's lifetime).
        app->appShellReader_ = std::move(plan.reader);
        // Retain the app-shell VM (a shared_ptr — the S441 MainViewModel wired to
        // the S442 composition). The live window's {Binding} data-context + the
        // S445 checkbox handler (a strong capture) must keep the VM alive for the
        // app's lifetime; owning it here makes the retention explicit + testable.
        app->appShellVm_ = std::move(plan.vm);
    }
    return app;
}

std::unique_ptr<ViewerApp>
ViewerApp::create_compiled_app_shell(const ViewerAppConfig& config,
                                     vaml::viewer::AppShellCompiledPlanResult compiled)
{
    // S444 — the `--compiled --app` launch path (the RELEASE app-shell). The
    // MainView.vbaml decoded through the S7 VBamlReader + the S440 finalize hand-off.
    if (!compiled.ok || !compiled.root)
    {
        // Report the structured reason (never silent) — a compiled-shell failure
        // means the release app cannot render its authored UI.
        std::fprintf(stderr, "vaml_viewer: compiled app-shell failed to load: %s\n",
                     compiled.detail.empty() ? "no root" : compiled.detail.c_str());
        return nullptr;
    }
    auto* uiRoot = dynamic_cast<vaml::UIElement*>(compiled.root.get());
    if (!uiRoot)
    {
        std::fprintf(stderr, "vaml_viewer: compiled app-shell root is not a UIElement (cannot render)\n");
        return nullptr;
    }

    // create_impl ADOPTS the compiled root + retains the S7 reader (compiledReader_),
    // the same release-path retention the S293 compiled-open viewer uses.
    std::unique_ptr<ViewerApp> app =
        create_impl(config, std::move(compiled.root), uiRoot, std::move(compiled.reader));
    return app;
}

std::unique_ptr<ViewerApp>
ViewerApp::create_impl(const ViewerAppConfig& config,
                       std::unique_ptr<vaml::DependencyObject> root,
                       vaml::UIElement* uiRoot,
                       std::unique_ptr<vaml::tools::VBamlReader> compiledReader)
{
    std::unique_ptr<ViewerApp> app(new ViewerApp());
    app->cfg_ = config;
    app->compiledReader_ = std::move(compiledReader);   // retained (empty in text mode)

    try
    {
        // ---- Loader (first; borrows nothing) ----
        // Constructed into the OWNED app->loader_ member (declared FIRST in the
        // class, destroyed LAST) — NOT a local that gets moved away. The S173
        // swapchain builders capture `&loader` into the Presenter (alive until
        // the app closes); that reference MUST point at the permanent loader, or
        // the first resize-time swapchain rebuild (a live tick) would call through
        // a moved-from/dead loader (null function pointers -> AV). This NO-GAP
        // lifetime fix is exactly what only the LIVE soup-to-nuts proof can catch.
        app->loader_ = std::make_unique<vaml::vulkan::VulkanLoader>();

        // ---- Window (GLFW; process-lifetime) ----
        // The window's Config uses `int` (GLFW contract); config.width/height are
        // uint32_t logical layout px -> narrow explicitly (never implicit narrowing,
        // rejected under /WX).
        // S223: the FILE-DROP callback is installed at window-creation time (the
        // S160 WindowCallbacks are owned by PlatformWindow at create()). The GLFW
        // drop path (glfwSetDropCallback; covers Win32 + X11) forwards here onto
        // the app's pending-drop slot. A drop with NO `.vaml` (drop_choice ->
        // nullopt) is silently ignored via the pure seam. No new locks (ADR-018):
        // GLFW fires this on the UI thread inside poll_events(), and run_loop()
        // drains the slot on that same thread.
        vaml::vulkan::WindowCallbacks winCallbacks;
        winCallbacks.on_drop =
            [app = app.get()](int count, const char* const* paths) {
                auto chosen = vaml::viewer::drop_choice(count, paths);
                if (chosen)
                {
                    app->pendingDrop_ = std::move(*chosen);
                    app->pendingDropApplied_ = false;
                }
            };
        // S224 — RENDERED-VIEW PAN & ZOOM: route the S160 mouse hooks into the
        // viewer's ViewState (the rendered VIEW, not editor chrome). mouse-move
        // pans when the left button is held (a drag); mouse-button arms/disarms the
        // drag (only the LEFT button pans); scroll zooms about the cursor. All
        // single-threaded on the UI thread (ADR-018 — inside poll_events()).
        winCallbacks.on_mouse_button =
            [app = app.get()](int button, int action, int /*mods*/) {
                // GLFW_MOUSE_BUTTON_LEFT == 0; GLFW_PRESS == 1, GLFW_RELEASE == 0.
                if (button == 0)
                    app->on_mouse_button_drag(app->cursorX_, app->cursorY_, action == 1);
            };
        winCallbacks.on_mouse_move =
            [app = app.get()](double x, double y) {
                app->on_mouse_drag(x, y);
            };
        winCallbacks.on_scroll =
            [app = app.get()](double /*xoffset*/, double yoffset) {
                app->on_scroll_zoom(app->cursorX_, app->cursorY_, yoffset);
            };

        // S595 (dep:S594) — `Window.AllowsTransparency` is a LIVE CONSUMED surface:
        // the loaded Window root's AllowsTransparency (Bool, owner "Window") gates
        // the OS-window transparency hint (S594) — a transparent Window opens a
        // per-pixel DWM-transparent OS window; every OTHER window stays OPAQUE (the
        // ROADMAP NON-conditional rule). `uiRoot` is the loaded UIElement root; a
        // Window root's authored AllowsTransparency flows into the config's
        // `transparentFramebuffer` flag (the S594 seam applies the hints in create()).
        vaml::vulkan::PlatformWindow::Config winConfig;
        winConfig.title  = config.title.c_str();
        winConfig.width  = static_cast<int>(config.width);
        winConfig.height = static_cast<int>(config.height);
        if (const auto* winRoot = dynamic_cast<const vaml::Window*>(uiRoot))
        {
            winConfig.transparentFramebuffer =
                winRoot->Get(::vaml::codec::cold_of("AllowsTransparency", ::vaml::owner_id_of("Window"))).get<bool>();
        }
        app->window_ = vaml::vulkan::PlatformWindow::create(winConfig, std::move(winCallbacks));
        if (!app->window_)
            return nullptr;

        // ---- Instance ----
        vaml::vulkan::VulkanInstance::Config icfg;
        icfg.enableValidation = true;   // a Debug build => validation layers ON
        app->instance_ = vaml::vulkan::VulkanInstance::create(*app->loader_, icfg);
        if (!app->instance_)
            return nullptr;

        // ---- Surface ----
        app->surface_ = vaml::vulkan::VulkanSurface::create(*app->loader_, *app->instance_, *app->window_);
        if (!app->surface_)
            return nullptr;

        // ---- Best present-capable GPU (S163) ----
        auto best = vaml::vulkan::gpu::select_best_gpu(
            *app->loader_, *app->instance_, app->surface_.get(),
            vaml::vulkan::gpu::preferred_gpu_env_name());
        if (!best || best->best.device == VK_NULL_HANDLE)
            return nullptr;

        // ---- Graphics+present queue family (S162) ----
        std::uint32_t famCount = 0;
        app->loader_->vkGetPhysicalDeviceQueueFamilyProperties(best->best.device, &famCount, nullptr);
        std::vector<VkQueueFamilyProperties> fams(famCount);
        app->loader_->vkGetPhysicalDeviceQueueFamilyProperties(best->best.device, &famCount, fams.data());
        vaml::vulkan::PresentSupportFn present = [&](std::uint32_t i) {
            VkBool32 s = VK_FALSE;
            return app->loader_->vkGetPhysicalDeviceSurfaceSupportKHR(best->best.device, i,
                                                                      app->surface_->surface(), &s) == VK_SUCCESS &&
                   s == VK_TRUE;
        };
        auto fam = vaml::vulkan::select_queue_family(fams.data(), famCount, present);
        if (!fam)
            return nullptr;

        // ---- Device (S169) ----
        app->device_ = vaml::vulkan::Device::create(*app->loader_, best->best, *fam);
        if (!app->device_)
            return nullptr;

        // ---- Negotiate the swapchain to learn the color + depth formats ----
        auto scCfg = vaml::vulkan::Swapchain::negotiate(
            *app->loader_, best->best.device, *app->surface_, config.width, config.height);
        const VkFormat colorFormat = scCfg ? scCfg->surfaceFormat.format : VK_FORMAT_B8G8R8A8_SRGB;
        const std::optional<VkFormat> depth = scCfg ? scCfg->depthFormat : std::nullopt;

        // ---- RenderPass (S165): color (+depth) at the negotiated formats ----
        app->renderPass_ = vaml::vulkan::RenderPass::create(
            *app->loader_, *app->device_, colorFormat, depth, VK_SAMPLE_COUNT_1_BIT);
        if (!app->renderPass_)
            return nullptr;

        // ---- S205 shader modules (the shared ui_vertex + the 3 UI fragments) ----
        app->uiVertex_ = vaml::vulkan::ShaderModule::create(*app->loader_, *app->device_,
                                                            vaml::vulkan::ui_vertex_spirv());
        app->sdfFrag_ = vaml::vulkan::ShaderModule::create(*app->loader_, *app->device_,
                                                           vaml::vulkan::sdf_text_fragment_spirv());
        app->solidFrag_ = vaml::vulkan::ShaderModule::create(*app->loader_, *app->device_,
                                                              vaml::vulkan::solid_color_fragment_spirv());
        app->borderFrag_ = vaml::vulkan::ShaderModule::create(*app->loader_, *app->device_,
                                                              vaml::vulkan::border_fragment_spirv());
        if (!app->uiVertex_ || !app->sdfFrag_ || !app->solidFrag_ || !app->borderFrag_)
            return nullptr;

        // ---- The S205 shared UiPipelineSpec (identical across kinds; SRGB) ----
        vaml::vulkan::ui::UiPipelineSpec plSpec;
        plSpec.renderPass     = app->renderPass_->render_pass();
        plSpec.colorFormat    = colorFormat;
        plSpec.hasDepth       = depth.has_value();
        plSpec.sampleCount    = VK_SAMPLE_COUNT_1_BIT;
        plSpec.extent         = { config.width, config.height };
        plSpec.vertexModule   = app->uiVertex_->shader_module();

        // The three UiPipelines SHARE one descriptor-set layout + one pipeline
        // layout (the S205 shared-layout contract — each create() builds the same
        // shared layout; we read it from the FIRST and reuse the handles for all
        // three in the UiScene::Spec).
        plSpec.fragmentModule = app->solidFrag_->shader_module();
        app->solidPipeline_ = vaml::vulkan::ui::UiPipeline::create(
            *app->loader_, *app->device_, plSpec, vaml::vulkan::ui::UiShaderKind::Solid);
        if (!app->solidPipeline_)
            return nullptr;
        app->sharedLayout_     = app->solidPipeline_->pipeline_layout();
        app->sharedSetLayout_  = app->solidPipeline_->descriptor_set_layout();

        plSpec.fragmentModule = app->sdfFrag_->shader_module();
        app->sdfPipeline_ = vaml::vulkan::ui::UiPipeline::create(
            *app->loader_, *app->device_, plSpec, vaml::vulkan::ui::UiShaderKind::SdfText);
        if (!app->sdfPipeline_)
            return nullptr;

        plSpec.fragmentModule = app->borderFrag_->shader_module();
        app->borderPipeline_ = vaml::vulkan::ui::UiPipeline::create(
            *app->loader_, *app->device_, plSpec, vaml::vulkan::ui::UiShaderKind::Border);
        if (!app->borderPipeline_)
            return nullptr;

        // ---- The S202 TextureAtlas (the SDF glyph atlas grid; 4096x2048, 16 cols x 8 rows) ----
        // 4096 % 16 == 0 && 2048 % 8 == 0 -> the S202 exact-grid contract. >= 95
        // tiles fills every printable-ASCII glyph (S203 FontAtlas requirement).
        app->atlas_ = vaml::vulkan::quad::TextureAtlas::create(
            *app->loader_, *app->device_, 4096u, 2048u, 16u, 8u);
        if (!app->atlas_)
            return nullptr;

        // ---- The S203 FontAtlas (bitmap glyphs into the S202 atlas) + the S204
        // SDF rasterizer. Build + upload so the atlas is shader-ready. ----
        app->fontAtlas_ = std::make_unique<vaml::vulkan::font::FontAtlas>(*app->atlas_);
        if (!app->fontAtlas_->load() || app->fontAtlas_->upload_glyphs() == 0u)
            return nullptr;
        app->sdfAtlas_ = std::make_unique<vaml::vulkan::font::SdfAtlas>(*app->atlas_, *app->fontAtlas_);
        if (!app->sdfAtlas_->build() || app->sdfAtlas_->upload_sdfs() == 0u)
            return nullptr;

        // ---- The S206 UiScene::Spec (the shared layout + 3 pipelines + the SDF atlas) ----
        vaml::vulkan::ui::UiScene::Spec sceneSpec;
        sceneSpec.renderPass     = app->renderPass_->render_pass();
        sceneSpec.colorFormat    = colorFormat;
        sceneSpec.extent         = { config.width, config.height };
        sceneSpec.pipelineLayout = app->sharedLayout_;
        sceneSpec.setLayout      = app->sharedSetLayout_;
        sceneSpec.sdfPipeline    = app->sdfPipeline_->pipeline();
        sceneSpec.solidPipeline  = app->solidPipeline_->pipeline();
        sceneSpec.borderPipeline = app->borderPipeline_->pipeline();
        sceneSpec.atlasView      = app->atlas_->image_view();
        sceneSpec.atlasSampler   = app->atlas_->sampler();
        sceneSpec.inFlightCount  = 3;   // the S166 ring depth (the S209 pool)

        // ---- The S212 create_device PRECONDITION gate ----
        if (!viewer_setup_ready(app->loader_->has_swapchain_loader(),
                                app->loader_->has_command_loader(),
                                app->renderPass_->render_pass(),
                                colorFormat,
                                app->atlas_->image_view(),
                                app->atlas_->sampler()))
        {
            return nullptr;
        }

        // ---- VamlRenderer (S212) — the LAST owner (declared last, borrowed everything) ----
        vaml::presentation::VamlRendererDeviceOptions hostOpts;
        hostOpts.loader     = app->loader_.get();
        hostOpts.device     = app->device_.get();
        hostOpts.surface    = app->surface_.get();
        hostOpts.renderPass = app->renderPass_->render_pass();
        hostOpts.sceneSpec  = sceneSpec;
        // The S173 presenter declaration (width/height/sampleCount/userData). The
        // `draw` member is filled by the host's internally-wired DrawBody.
        hostOpts.presenter.width       = config.width;
        hostOpts.presenter.height      = config.height;
        hostOpts.presenter.sampleCount = VK_SAMPLE_COUNT_1_BIT;
        // S592 — the hard host clear constant (clearR/G/B/A) is REMOVED: the
        // per-window clear is now DERIVED from the resolved Window.Background +
        // AllowsTransparency (clear::decide_clear, the WPF mirror). The
        // clear* fields default opaque-black; record_draw supersedes them.
        (void)0;

        app->renderer_ = vaml::presentation::VamlRenderer::create_device(hostOpts);
        if (!app->renderer_)
            return nullptr;

        // S409_1 — install the REAL ATLAS-AWARE VisualOf so TextBlocks render
        // their FULL multi-glyph content through the REAL SDF atlas (per-glyph
        // quads with per-glyph atlas UVs), instead of the vertical-slice default's
        // single nominal full-atlas glyph (which was invisible on screen). Every
        // other element delegates to the default classifier unchanged.
        (void)app->install_atlas_visual_of();

        // ---- Attach the REAL core visual tree + frame size (the soup-to-nuts producer) ----
        // ADOPT the tree into the app (unique_ptr move preserves the object, so
        // `uiRoot` stays valid — the object does not move). The host BORROWS the
        // root; rooting it here keeps it alive for the app's lifetime.
        app->root_ = std::move(root);
        if (!app->renderer_->set_root(uiRoot))
            return nullptr;
        app->renderer_->set_frame_size(static_cast<float>(config.width),
                                       static_cast<float>(config.height));

        // PUBLISH the initial declaration: arrange + encode + publish the loaded
        // tree into the retained render path NOW (not lazily on the first frame).
        // Without this, the first run_loop tick finds no scene to record
        // (recorded=false), tick() returns nullopt WITHOUT submitting/presenting
        // or advancing its frame slot, and the NEXT tick blocks/crashes waiting
        // on a fence the never-submitted frame left unsignaled. This is the
        // NO-GAP soy-to-nuts step ONLY a live render can prove.
        app->renderer_->invalidate();

        // ---- S222_1: arm the OPTIONAL file-watch live reload ----
        // When config.filePath is non-empty, the host re-renders the declared tree
        // on a file mtime change. The reload re-runs the whole S5 path (re-adopt ->
        // set_root -> set_frame_size -> invalidate -> retained record/present) with
        // ZERO imperative tree-building. On a load failure the app KEEPS the
        // last-good tree + reports to stderr (never silent). S222 behavior is
        // unchanged when filePath is empty (no watcher is built).
        if (!config.filePath.empty())
        {
            app->reloader_ = std::make_unique<vaml::viewer::LiveReload>(config.filePath);
            // S293 — in compiled mode the reload RECOMPILES .vaml→.vbaml (vamlcc
            // in-process via the compiled_open seam) then reopens through the S7
            // reader; otherwise it re-binds the declared tree via the S256 seam.
            if (app->compiledReader_)
            {
                app->reloader_->on_reloaded(
                    [app = app.get()](std::unique_ptr<vaml::DependencyObject> /*newRoot*/) {
                        // The compiled reload re-reads the watched file through
                        // load_compiled_file: a .vaml recompiles (vamlcc) then loads
                        // via the S7 VBamlReader; a .vbaml loads directly. On a
                        // success it re-adopts the compiled root + retained reader
                        // through the whole S5 path (apply_reload); on failure the
                        // last-good compiled tree is kept + reported (never silent).
                        vaml::viewer::CompiledOpenResult c =
                            vaml::viewer::load_compiled_file(app->cfg_.filePath);
                        if (!c.ok)
                        {
                            std::fprintf(stderr,
                                         "vaml_viewer: compiled reload failed for '%s': %s (keeping the last-good tree)\n",
                                         app->cfg_.filePath.c_str(), c.detail.c_str());
                            return;
                        }
                        app->compiledReader_ = std::move(c.reader);
                        (void)app->apply_reload(std::move(c.root));
                    });
            }
            else
            {
            app->reloader_->on_reloaded(
                [app = app.get()](std::unique_ptr<vaml::DependencyObject> newRoot) {
                    // S256 — the reload RE-BINDS the declared tree through the S256
                    // seam (the app-constructed VM + retained reader + the S252
                    // {Binding} resolution) so the bound Dim lands on the Opacity DP
                    // the S208 encoder folds. The text is re-read from the watched
                    // file (the S221 seam). On a bind failure the last-good tree is
                    // kept + reported (never silent, never blank).
                    std::string text = vaml::viewer::read_file_text(app->cfg_.filePath);
                    if (text.empty() || !app->bind_and_render(text))
                    {
                        // Fall back to the un-bound reopen (apply the freshly loaded
                        // root) so a non-binding edit still re-renders as S222_1 did.
                        (void)app->apply_reload(std::move(newRoot));
                    }
                });
            }
            app->reloader_->on_reload_error(
                [path = config.filePath](const std::string& detail) {
                    std::fprintf(stderr, "vaml_viewer: reload error for '%s': %s (keeping the last-good tree)\n",
                                 path.c_str(), detail.c_str());
                });
            app->reloader_->on_file_disappeared(
                [path = config.filePath]() {
                    std::fprintf(stderr, "vaml_viewer: '%s' disappeared; keeping the last-good tree rendering\n",
                                 path.c_str());
                });
            app->reloader_->begin();
        }

        // The loader member is owned for the app's lifetime (declared FIRST,
        // destroyed LAST — it outlives the renderer + every borrowed handle).
        return app;
    }
    catch (const std::exception&)
    {
        return nullptr;   // any throw (e.g. loader not found) -> no-throw create
    }
}

bool ViewerApp::reopen(std::unique_ptr<vaml::DependencyObject> newRoot)
{
    // S223: the SINGLE reopen HANDLER — a thin public wrapper over apply_reload so
    // drop-reopen and file-watch reload share ONE reopen path (no drift). A dropped
    // `.vaml` therefore reopens exactly like the S222_1 "edit → reload → same tree"
    // path re-runs: re-adopt + set_root + set_frame_size + invalidate (whole S5 path,
    // ZERO imperative tree-building). Returns false (last-good KEPT) on a null /
    // non-UIElement root — never a blank or garbage render.
    return apply_reload(std::move(newRoot));
}

bool ViewerApp::bind_and_render(const std::string& text)
{
    // S11q — the SEED-context reload path (S620+S621, viewer_seed_context.h).
    // For a generic file (the reload path with NO hand-authored VM), the SEED
    // context injects a placeholder data-context BEFORE BindExtensions so a
    // bound-but-data-empty .xaml renders VISIBLE placeholder layout instead of
    // black/transparent. This is the S620+B2 injection, viewer-only (the lib
    // binding engine is untouched). A clean bind ADOPTS the seeded bound tree.
    vaml::viewer::ViewerSeedPlanResult plan = vaml::viewer::run_viewer_seed_plan(text, /*seedEnabled=*/true);
    if (!plan.ok || !plan.root)
    {
        std::fprintf(stderr, "vaml_viewer: reload bind failed: %s (keeping the last-good tree)\n",
                     plan.detail.empty() ? "no root" : plan.detail.c_str());
        return false;
    }
    // ADOPT the seeded bound tree + retain the seed VM/reader (they keep the
    // S243 live wires armed; a later seed change re-pushes the visible value).
    root_          = std::move(plan.root);
    bindingVM_     = std::move(plan.seedVm);
    bindingReader_ = std::move(plan.reader);

    auto* uiRoot = dynamic_cast<vaml::UIElement*>(root_.get());
    if (!uiRoot)
        return false;
    if (renderer_)
    {
        if (!renderer_->set_root(uiRoot))
            return false;
        renderer_->set_frame_size(static_cast<float>(cfg_.width), static_cast<float>(cfg_.height));
        (void)renderer_->invalidate();   // the whole S5 path re-runs on the seeded bound tree
    }
    return true;
}

bool ViewerApp::install_atlas_visual_of()
{
    // S409_1 — the REAL ATLAS-AWARE classifier. Requires the SDF + font atlases
    // (built in create_impl) ready. Falls back to the default classifier (via
    // `default_visual_of()`) when the atlases aren't available — the current
    // behaviour, never a crash.
    if (!renderer_ || !atlas_ || !fontAtlas_ || !sdfAtlas_)
        return false;
    if (!sdfAtlas_->built() || !fontAtlas_->loaded())
        return false;

    const vaml::vulkan::quad::AtlasLayout layout = atlas_->layout();

    // The atlas metrics provider for build_text_glyph_items: per codepoint, the
    // TEXT layout + per-glyph atlas UVs are derived INDEPENDENTLY (the layout
    // uses advance only — the FontAtlas advance; the UV/render datum uses the
    // SDR slot). We build per-glyph quads via build_text_glyph_items, so the
    // provider reads the FONT advance + the SDF slot (tile) for each codepoint.
    const auto metrics = [this, layout](std::uint32_t cp) -> vaml::vulkan::ui::TextGlyphRender {
        vaml::vulkan::ui::TextGlyphRender tr;
        const vaml::vulkan::font::GlyphSlot fs = fontAtlas_->slot_for(cp);
        if (!fs.hasCoverage || !vaml::vulkan::font::glyph_metrics_valid(fs.metrics))
            return tr;   // unmapped -> no quad (still occupies its advance via layout)
        tr.advance  = fs.metrics.advance;
        tr.hasGlyph = sdfAtlas_->has_slot(cp);
        if (tr.hasGlyph)
        {
            const vaml::vulkan::font::SdfGlyph sg = sdfAtlas_->slot_for(cp);
            tr.tileIndex = sg.tileIndex;
            tr.cellW     = static_cast<float>(layout.tileW);
            tr.cellH     = static_cast<float>(layout.tileH);
        }
        return tr;
    };

    // The layout metrics provider for text_layout_plan (core): a real advance
    // from the FontAtlas. A non-coverage glyph still occupies its advance.
    const vaml::TextGlyphMetrics layoutMetrics =
        [this](std::uint32_t cp) -> vaml::TextGlyphMetric {
        const vaml::vulkan::font::GlyphSlot fs = fontAtlas_->slot_for(cp);
        if (!fs.hasCoverage || !vaml::vulkan::font::glyph_metrics_valid(fs.metrics))
            return vaml::TextGlyphMetric{ 0.0f, false };
        return vaml::TextGlyphMetric{ fs.metrics.advance, true };
    };

    renderer_->set_visual_of(
        [layoutMetrics, metrics, layout](const vaml::UIElement& e) -> vaml::vulkan::ui::ElementVisual {
            // A REAL TextBlock renders its full multi-glyph content through the
            // REAL SDF atlas. Every other element -> the default classifier.
            const auto* text = dynamic_cast<const vaml::TextBlock*>(&e);
            if (text == nullptr)
                return vaml::presentation::classify_merge_element(e);

            vaml::vulkan::ui::ElementVisual v = vaml::presentation::classify_merge_element(e);
            v.kind = vaml::vulkan::ui::MaterialKind::Text;

            const vaml::Rect r = e.final_rect();
            const float fs = static_cast<float>(text->font_size());
            if (r.width <= 0.0f || r.height <= 0.0f || fs <= 0.0f)
                return v;   // no arranged box -> nothing to draw (default is degenerate)

            // The wrapped layout at the Text's available width, using REAL atlas
            // advances (the S400 measure/wrap rule at render size).
            const vaml::TextLayoutPlan plan = vaml::text_layout_plan(
                text->text(), fs, r.width, layoutMetrics);

            // The resolved foreground color (S643b-1: Foreground is a Brush
            // OBJECT; read its color() directly).
            const vaml::Color fg = text->foreground()->color();

            // Emit EVERY placed + renderable glyph as a per-glyph atlas quad.
            std::vector<vaml::vulkan::ui::DrawItem> glyphs;
            (void)vaml::vulkan::ui::build_text_glyph_items(
                plan, r.y, layout, metrics, fg, glyphs);
            v.glyphs = std::move(glyphs);
            return v;
        });
    return true;
}

bool ViewerApp::apply_reload(std::unique_ptr<vaml::DependencyObject> newRoot)
{
    if (!newRoot)
        return false;
    auto* uiRoot = dynamic_cast<vaml::UIElement*>(newRoot.get());
    if (!uiRoot)
        return false;   // not a UIElement -> cannot render; the app keeps the last-good tree

    // ADOPT the new tree (unique_ptr move preserves the object, so `uiRoot` stays
    // valid — the object does not move). The host BORROWS the root; rooting it here
    // keeps it alive for the app's lifetime, and the OLD tree is released below.
    root_ = std::move(newRoot);

    if (!renderer_)
        return true;   // no host (headless create() path) — the adoption is enough
    if (!renderer_->set_root(uiRoot))
        return false;
    renderer_->set_frame_size(static_cast<float>(cfg_.width), static_cast<float>(cfg_.height));
    // The whole S5 path re-runs: arrange + encode + publish (the S222 producer path,
    // re-invoked — NOT hand-built). The retained renderer records + presents the
    // re-declared tree; the swapchain/presenter/device are NOT recreated.
    (void)renderer_->invalidate();
    return true;
}

// ---------------------------------------------------------------------------
// S224 — RENDERED-VIEW PAN & ZOOM input hooks (the rendered VIEW, not editor chrome)
// ---------------------------------------------------------------------------

void ViewerApp::on_mouse_button_drag(double x, double y, bool buttonLeftDown)
{
    cursorX_ = x;
    cursorY_ = y;
    // A left-button DOWN arms the drag (pan on subsequent move); a left-button UP
    // (or any other button) disarms it. Pan is continuous (nothing latches beyond
    // the drag), so a re-armed drag starts from the CURRENT cursor each time.
    dragArmed_ = buttonLeftDown;
    dragLastX_ = x;
    dragLastY_ = y;
}

void ViewerApp::on_mouse_drag(double x, double y)
{
    cursorX_ = x;
    cursorY_ = y;
    if (!dragArmed_)
        return;
    // PAN (drag): accumulate the cursor delta (logical px) into the view. +Y is
    // DOWN (screen space, matching the S123/S124 top-left layout). The pan is
    // continuous across moves — each move folds (dx, dy) onto the accumulated view.
    const double dx = x - dragLastX_;
    const double dy = y - dragLastY_;
    dragLastX_ = x;
    dragLastY_ = y;
    apply_pan(view_, dx, dy);
    push_view_transform();
}

void ViewerApp::on_scroll_zoom(double x, double y, double yoffset)
{
    cursorX_ = x;
    cursorY_ = y;
    // ZOOM (wheel): zoom about the CURSOR so the content under the pointer stays
    // put (anchor-preserving, clamped [kMinZoom, kMaxZoom]). The wheel delta is a
    // small signed step; a gentle exponential maps a line to a bounded factor so
    // a single notch (typically ±1) does not teleport the zoom.
    const double factor = std::exp(yoffset * 0.15);
    zoom_about(view_, x, y, factor);
    push_view_transform();
}

void ViewerApp::push_view_transform()
{
    if (!renderer_)
        return;   // headless create() path — nothing to push (state is still observed)
    // Fold the S224 ViewState into the S208 Matrix2D and hand it to the S213
    // render surface (composed into the plan mvp at the next present). Redraw-only,
    // NOT a re-encode (the scene content is unchanged).
    renderer_->set_view_transform(to_matrix(view_));
}

int ViewerApp::run_loop()
{
    if (!renderer_ || !window_)
        return 1;

    // The deterministic headful auto-close for the local gate: when
    // VAML_VIEWER_AUTO_CLOSE_MS is set, the loop closes after the elapsed time
    // (so [both apps, not CI] live demo is scriptable deterministically).
    // Used by both MSVC (the S163 secure-variant precedent via _dupenv_s) and
    // clang/POSIX (std::getenv — C4996 is an MSVC-only deprecation, so no guard
    // is needed on the Linux CI lane).
    std::uint64_t deadlineMs = 0;
#if defined(_MSC_VER)
    char* envBuf = nullptr;
    std::size_t envLen = 0;
    const char* autoClose = nullptr;
    if (_dupenv_s(&envBuf, &envLen, "VAML_VIEWER_AUTO_CLOSE_MS") == 0 && envBuf)
        autoClose = envBuf;
    if (autoClose)
        deadlineMs = static_cast<std::uint64_t>(std::strtoull(autoClose, nullptr, 10));
    if (envBuf)
        std::free(envBuf);
#else
    const char* autoClose = std::getenv("VAML_VIEWER_AUTO_CLOSE_MS");
    if (autoClose)
        deadlineMs = static_cast<std::uint64_t>(std::strtoull(autoClose, nullptr, 10));
#endif
    const auto loopStart = std::chrono::steady_clock::now();

    // S224 — the deterministic LIVE rendered-view pan/zoom exercise for the local
    // gate: when VAML_VIEWER_VIEW_DEMO_MS is set, the run_loop programmatically
    // pans + zooms the rendered view (the S208 Matrix2D fold through the viewer's
    // ViewState -> renderer_->set_view_transform) so the composed view mvp path is
    // exercised on a REAL driver, not just the headless ctest math. It requests
    // a pan + a zoom about a cursor, then keeps the view for the demo duration
    // (auto-close teardown still runs after, exit 0). Deterministic + scriptable.
    std::uint64_t viewDemoMs = 0;
    {
        const char* viewDemoE = nullptr;
#if defined(_MSC_VER)
        char* viewEnvBuf = nullptr;
        std::size_t viewEnvLen = 0;
        if (_dupenv_s(&viewEnvBuf, &viewEnvLen, "VAML_VIEWER_VIEW_DEMO_MS") == 0 && viewEnvBuf)
            viewDemoE = viewEnvBuf;
#else
        viewDemoE = std::getenv("VAML_VIEWER_VIEW_DEMO_MS");
#endif
        if (viewDemoE)
            viewDemoMs = static_cast<std::uint64_t>(std::strtoull(viewDemoE, nullptr, 10));
#if defined(_MSC_VER)
        if (viewEnvBuf)
            std::free(viewEnvBuf);
#endif
    }
    bool viewDemoApplied = false;
    const auto viewDemoStart = std::chrono::steady_clock::now();

    // The change-driven loop: poll the window events, then tick the host. The
    // first frame is invalidated (the initial arrange+encode+publish).
    // lastResizeW/H track the last size forwarded to request_resize so a resize
    // is requested ONLY on an actual change (never a spurious per-frame rebuild —
    // each request_resize queues a full S167_1 swapchain recreation).
    std::uint32_t lastResizeW = 0u, lastResizeH = 0u;
    while (!window_->should_close())
    {
        window_->poll_events();

        // Resize: forward the window's current framebuffer size as a logical frame
        // (S213 DPI derives the scale from it). The Presenter handles the swapchain
        // recreation transactionally (S167_1). Request only on a genuine change.
        int fbw = 0, fbh = 0;
        window_->get_framebuffer_size(&fbw, &fbh);
        if (fbw > 0 && fbh > 0 &&
            (static_cast<std::uint32_t>(fbw) != lastResizeW ||
             static_cast<std::uint32_t>(fbh) != lastResizeH))
        {
            renderer_->request_resize(static_cast<std::uint32_t>(fbw), static_cast<std::uint32_t>(fbh));
            lastResizeW = static_cast<std::uint32_t>(fbw);
            lastResizeH = static_cast<std::uint32_t>(fbh);
        }

        // The change-driven gate: render (the first frame is always a change;
        // subsequent frames tick for the retained re-render + consume-ahead).
        (void)tick_host(*renderer_, /*invalidated=*/true, /*tickDue=*/true);

        // S222_1: poll the file-watch live reload (only when armed — config.filePath
        // was non-empty). A Changed/Appeared event re-runs the whole S5 path
        // (apply_reload -> set_root -> set_frame_size -> invalidate); the retained
        // renderer records + presents the re-declared tree. A load failure keeps
        // the last-good tree + reports to stderr (never silent). Idle polls are the
        // KeepLast no-op. No new locks (ADR-018): single-threaded, UI thread.
        if (reloader_)
            (void)reloader_->check();

        // S223 drag-and-drop: drain a pending `.vaml` drop. A drop stores the chosen
        // path (pendingDrop_); on the THIS-frame drain we load_file + reopen (the
        // whole S5 path re-runs via reopen -> apply_reload). A load failure / a
        // dropped non-renderable path reports to stderr and KEEPS the last-good tree
        // (never blank). pendingDropApplied_ guards against re-applying the same drop
        // on every frame — it re-arms only when a NEW drop lands (create()'s hook
        // clears it). Single-threaded, UI thread (ADR-018).
        if (pendingDrop_ && !pendingDropApplied_)
        {
            pendingDropApplied_ = true;   // latch: apply this drop exactly once
            const std::string path = *pendingDrop_;
            vaml::LoadResult dropped = vaml::load_file(path);
            if (dropped.ok && dropped.root)
            {
                if (!reopen(std::move(dropped.root)))
                {
                    std::fprintf(stderr,
                                 "vaml_viewer: dropped '%s' produced a non-UIElement root; keeping the last-good tree\n",
                                 path.c_str());
                }
            }
            else
            {
                std::fprintf(stderr, "vaml_viewer: dropped '%s' failed to load: %s (keeping the last-good tree)\n",
                             path.c_str(), dropped.detail.c_str());
            }
        }

        // S224 — the LIVE rendered-view pan/zoom exercise: apply the programmatic
        // view once (early in the loop) so the composed view mvp path is proven on
        // a real driver. Drag (pan) via apply_pan on the state, zoom via
        // zoom_about about the window center, then push the fold into the host.
        if (viewDemoMs > 0u && !viewDemoApplied &&
            viewer_deadline_elapsed(viewDemoStart, 1u))
        {
            viewDemoApplied = true;
            apply_pan(view_, 60.0, 40.0);                        // pan down-right
            zoom_about(view_, static_cast<double>(cfg_.width) / 2.0,
                       static_cast<double>(cfg_.height) / 2.0, 1.5);   // zoom about center
            push_view_transform();                               // -> set_view_transform
        }

        // The deadline (VAML_VIEWER_AUTO_CLOSE_MS): once elapsed, close the window.
        if (autoClose && viewer_deadline_elapsed(loopStart, deadlineMs))
        {
            window_->request_close();
        }
    }
    return 0;
}

} // namespace vaml::viewer
