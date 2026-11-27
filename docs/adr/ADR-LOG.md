# ADR Log — VAML

> Architecture Decision Records. Seeds recorded during planning; each becomes a full ADR
> (Context / Decision / Consequences) as the project proves or revises it. New ADRs append at the bottom.
> NOTE: per ADR-017 this is v2-as-v1 — a production first version, not a throwaway POC.

## ADR-001 — Two-path fidelity: build-time compiler is the BAML analogue; POC ships runtime parse first
- Status: ACCEPTED (seed)
- Context: XAML's value comes from a compile step (XamlCompiler → BAML) that the runtime reads, not the text.
  We need the same for VAML ("VBAML") to hide IP and start fast.
- Decision: Long-run there is a build-time compiler (`vamlcc`, text → binary VBAML). The POC ships the runtime
  parser (Sprint 2) first to move fast; the compiler is produced in Sprint 7 and becomes the release path.
- Consequences: Runtime parser = developer tool; compiled form = release. Intellectual-property and speed live
  in the compiler.

## ADR-002 — Threading: 1 render thread (GPU/command buffers) + N UI/work threads (scene graph), change ring
- Status: ACCEPTED (seed)
- Context: XAML/WPF splits render vs dispatcher. Single-threaded rendering is a dead end for GPU-driven UI.
- Decision: Render thread owns Vulkan device/swapchain/command buffers and draws a retained scene; UI/work
  threads own scene-graph shards and mutate via a change ring (messages + copy-on-write for hot nodes).
- Consequences: Input marshalling (dispatcher), per-thread change queues, thread-affinity enforcement all
  follow from this model. POC proves single-thread first, multi-thread arrives S14.

## ADR-003 — Distribution: consumer chooses shared (dll/so) or static (lib/.a); static default [REVISED 2]
- Status: ACCEPTED (seed; REVISED again per user — IP-hiding framing removed)
- Context: VAML is **MIT-public** — the library code has **no IP to protect**. Static linking is chosen
  here as a **build-model preference** (no DLLs/leaks, local determinism, whole-program optimization/LTO),
  not as IP hiding. A consumer APP may statically link to compile **its own** IP into a single exe — that
  is an app-level concern, not this library's.
- Decision: `VAML_BUILD_SHARED` (default OFF) → shared outputs when ON, static when OFF. Consumer decides.
  Static is a build option for determinism + LTO, NOT a mandate and NOT IP hiding. The earlier
  "static is recommended for IP-hiding" wording is RETRACTED.
- Consequences: CMake artifact model must support both; packaging must offer both. The "closed ABI
  surface" / export-machinery-as-IP-hiding language (artifact-model.cmake, architecture §7, S921) is
  corrected to "build-model plumbing only" at its recorded sites. This MIT-public lib has no runtime ABI
  boundary to defend (static link → consumer *is* the exe); public headers are the API surface, not an
  "ABI facade."

## ADR-004 — Language & error model: C++ latest, no exceptions in release hot paths, single allocator
- Status: ACCEPTED (seed)
- Context: C++ latest (MSVC VS 2026 / Clang via CMake). Predictable hot paths should not throw.
- Decision: C++ latest; release hot paths use error codes, exceptions allowed in non-hot/init paths; single
  allocator policy (see S14).

## ADR-005 — Events/callbacks: Signal<T> + token unsubscribe; XAML-faithful routed events (bubble/tunnel)
- Status: ACCEPTED (seed)
- Context: C# `event` must map to C++. Routed events are core to XAML-faithful behavior.
- Decision: `Signal<T>` with token-based removal; routed events (bubbling + tunneling + `handled`) built on it.
  Hot paths avoid type-erasure (typed function pointers / `std::move_only_function`).
- Consequences: Markup `Click="OnClick"` wiring relies on the factory/name registry (ties into ADR-006).

## ADR-006 — DI: static composition root for app deps + element-factory registry for UI composition; NO generic
##         string-driven setter injection from markup
- Status: ACCEPTED (seed)
- Context: C# DI relies on reflection; C++ has none. Generic "set property by name string" injection is a
  poor-man's reflection and not worth it.
- Decision: App business dependencies live in a STATIC composition root (user's existing style, Boost.DI or
  hand-rolled). The only dynamic-from-markup mechanism is an ELEMENT FACTORY REGISTRY (`"Button"` → factory
  fn) needed for UI composition. Generic setter injection from markup is explicitly avoided.
- Consequences: Ownership (unique/shared/raw) is decided explicitly at every DI seam; replaces GC semantics.

## ADR-007 — Build environment: Windows 11 + VS 2026 (MSVC) and/or CMake on Windows/Linux (Clang); CMake canonical
- Status: ACCEPTED (seed)

## ADR-008 — MVVM: VAML ships its OWN lightweight MVVM layer (ObservableObject, RelayCommand, RoutedEvent);
##         NO library composition type, NO Messenger, NO DI container — the engineer authors the composition
- Status: ACCEPTED (seed; REVISED at S250 to strike the now-retracted CompositionRoot + Messenger)
- Context: Developers want MVVM niceties without C#/XAML. Prism-style runtime modularity is high-risk in C++
  (no reflection, static-link IP model).
- Decision: Ship the ViewModel-friendly 80% (ObservableObject, RelayCommand, RoutedEvent). The library ships
  NO composition type — NO library CompositionRoot, NO runtime container, NO ViewModelLocator/DI/pub-sub
  (S250: the Messenger step + its tests were REMOVED at S248/S249; pub/sub is not VAML's domain to impose).
  App composition is STATIC APP-OWNED (S250): the engineer authors their own VM/repository/command
  construction with plain constructors + their wiring; the only dynamic-from-markup mechanism is the ELEMENT
  FACTORY REGISTRY (ADR-006) needed for UI composition. The library only DOCUMENTS the pattern. Prism-style
  runtime modularity + region navigation: OUT for v1 (per ADR-017 this is v2-as-v1).
- Consequences: The v1 app itself is an MVVM app (bootstrap the hard binding/event pieces early). No generic
  setter injection from markup. The diagnostics channel + binding policy are reached by a PLAIN ACCESSOR on
  each layer (S250_1, ADR-016: one channel, two consumers), never through a library DI slot.

## ADR-009 — Tests: doctest framework + adapted (ported) Shouldly-style fluent assertion DSL, MSPST-decoupled
- Status: ACCEPTED (seed)
- Context: User's Shouldly.h (fluent asserts) is locked to MSTest/VS-only and non-portable to Linux.
- Decision: Port Shouldly.h to `src/core/assert/Shouldly.h`: strip MSTest refs (`Assert::Fail`), `__forceinline`,
  Windows-only bits; pluggable failure sink (default throws `TestFailureException`); keep ALL predicate names
  identical. Pair with doctest (single-header, cross-platform MSVC+Clang, debug-friendly, fast).
- Consequences: Same fluent syntax the team likes; no VS-only lock-in; Linux CI works; stack stays debuggable.

## ADR-010 — Async: Task/Executor continuation model, NOT compiler coroutine keywords
- Status: ACCEPTED (seed); RE-POINTED at Sprint-8 review to **Sprint 11a** (the Dispatcher + co_async +
  InvokeAsync multithreaded-UI construction). The `Task<T>`/`Executor` continuation model + co_async/
  co_await facade is now delivered at Sprint 11a's own step (S451–S453), NOT in Sprint 8 — Sprint 8 is
  single-threaded + single-instance + zero-new-lock (the Dispatcher/Task skeleton originally started in
  Sprint 8 was DEFERRED there; no shipped code depends on it).
- Context: C# async/await requires keywords; C++20 coroutines need compiler keyword support (MSVC has it, but
  the model we want is continuation-based and unifies with thread marshalling).
- Decision: Build a minimal `Task<T>` + `Executor` with `.then()` chaining, continuation scheduling, and
  cancellation. Coroutine sugar (co_async/co_await), delivered at Sprint 11a, is an optional facade over this
  same machinery. The app MAY inject its own dispatcher/executor via the S450 `IAsyncDispatcher` replaceable
  seam ("we do not force uses that use their own async runtime to use ours").
- Consequences: `co_await` is not required at the core; async unifies with the render/UI thread ring; a
  future coroutine layer can be layered on. FIRST Task usage lands at Sprint 11a. (Sprint 8's original
  "first Task usage in S326" no longer applies — S326/S327 are deferred to 11a.)

## ADR-011 — Layer rule: `src/core` NEVER depends on Vulkan/GLFW; only `src/vulkan` may
- Status: ACCEPTED (enforced by CMake from S001)
- Context: The framework language/runtime must stay pure and testable without a GPU.
- Decision: Core (property, parser, layout, scene, binding, style, controls) has zero Vulkan/GLFW deps.
  The `-vulkan` backend is the only layer that touches GPU. CMake enforces the include/export boundary.
- Consequences: Core is unit-testable without a GPU; the Vulkan backend can be swapped without touching core.

## ADR-012 — GPU-driven, retained-data rendering is the governing renderer principle
- Status: ADOPTED (codified before S001)
- Context: Legacy event-driven rerasterize-every-frame UI keeps the UI thread busy and re-issues
  unchanged content. The author's proven correction: put everything in the GPU, send only changes, keep
  the CPU calm. Vulkan (unlike OpenGL) structurally supports retained resources, reusable command buffers,
  multi-threaded recording, async queues, and GPU-driven (indirect) dispatch.
- Decision: VAML rendering MUST obey docs/design/GPU-DRIVEN-PRINCIPLE.md: retained-first, change-driven,
  calm threads, batching by a small fixed material set, explicit sync/lifetime, async queues where they pay,
  and (target) GPU-driven draw dispatch. Any step conflicting with it is wrong and must change, not the doc.
- Consequences: Renderer must meet R1–R9; ceremony contained in RAII (S168); validation gates (S214/S726);
  Sprint 14 delivers the full GPU-driven form. Added to the design/ADR cross-reference set.

## ADR-013 — User guide: `docs/guide/` is the commercial user guide (C#→VAML C++ application gap), authored
##         as a "For Dummies"-style hand-holding reference, tracked under Sprint 18 (S940–S953)
- Status: ACCEPTED (planning)
- Context: The open doc gap is the application-tier C++ that replaces C#/WPF/MVVM code — not C++ and not
  general VAML/XAML, both of which have ample materials. The project's own guard rails (evidence-not-spec,
  S480/S448) require the guide to cite exact roadmap tokens and never document unimplemented API.
- Decision: Author `docs/guide/*.md` (README front-matter + Parts I–V chapters + appendices) faithful to the
  "For Dummies" series conventions. Deletes/adds of guide files are frozen after Sprint 18 scaffold (the
  "no new md files" budget); future work edits in place. The guide CI gate is S951 (compile every snippet),
  ship/index S952, refactor gate + close-out S953.
- Consequences: Guide naming/prose follows the Dummies shape; every evidence token must resolve to a real
  roadmap step or a stabilized public-facade symbol (S920/S921); content is filled as the API stabilizes.

## ADR-014 — Cross-cutting "nothing fails silently" policy (icons, bindings, layout, threading)
- Status: ACCEPTED (seed)
- Context: Two unspoken goals of the project are the same disease — icons silently degrade/dither, bindings
  silently null-out. The cure is one principle the project's own guard rails (NO-GAP, NO-LAZY-LLM) already
  demand.
- Decision: **Nothing fails silently in debug; every failure is structured data the app may route; the UI
  always degrades to a fallback and never crashes.** A failure the programmer can't see is a bug; a failure
  the user sees as a crash is worse. The **diagnostics channel and the control-flow/fallback channel are
  always separate** — a subscriber gets information, never control. Formalized as the S726 (Sprint 15)
  error-taxonomy/diagnostics-channel specialization.
- Consequences: ADR-015 (icons) and ADR-016 (bindings) are concrete applications of this rule.

## ADR-015 — Icon rendering: single quad engine; PNG/SVG are source raster formats, not vector-on-screen
- Status: ACCEPTED (seed)
- Context: WPF is poor at transparent icons because it treats them as bitmaps re-scaled per target, and
  multicolor/vector assumptions risked dragging in a second renderer. A "vector vs raster engines" premise
  was entertained but is FALSE here — Vulkan in this project is a quad/texture renderer (S200) with no
  vector path, and fonts are already rasterized once into the atlas (S203/S204).
- Decision: ONE quad renderer. PNG and SVG are BOTH **source asset formats**, each rasterized ONCE into
  the texture atlas (S202) exactly like fonts. Monochrome icons = single-channel alpha mask, tinted at
  sample in the quad shader (S205) with Foreground (no bitmap color-effect recompositing); multicolor =
  rasterized color texture. `TintMode` = { Preserve | Monochrome }. Resolution restricted to the packaged
  resource set (reject external paths/scripts — C++ has no safe runtime, so this is a security rule, not
  hygiene). Missing/unsupported → deliberate fallback glyph + diagnostic (NO-GAP).
- Consequences: Icons are fixed-resolution after rasterization; runtime re-scale/retint uses a DPI texel
  size family (S213_1), not true vector. Image scaling policy { none | down-only | both } (default none):
  N_physical = logical × dpiScale; "none" picks max authored texels ≤ N_physical and never resamples —
  "pixels are pixels" is TRUE once measured in physical pixels. True vector-on-screen is a post-1.0
  production path renderer feature, deferred deliberately. Tokens: S202_1 (import), S205_1 (mask tint),
  S213_1 (size family), S360_1 (IconKey resource), S400_1 (Icon control), S528_1 (gallery).

## ADR-016 — Binding failures: classed (Class A fails fast, Class B degrades) + programmable diagnostics sink
- Status: ACCEPTED (seed)
- Context: WPF binding errors are silent-dynamic (reflection): trace-only, unreachable by app code, and it
  "must not throw" because resolution is dynamic. VAML is deterministic and statically typed, so it can do
  strictly better.
- Decision: Bindings are **classed**:
  - **Class A** (static/authoring error — typo, wrong hop type, converter signature) → fail fast at
    **compile-time** (vamlcc, S280_1/S826_1) or **bind-time** (S242_1 `Strict`); loud by default in debug.
  - **Class B** (defined runtime data outcome — null chain, converter rejects a value, two-way write
    rejected, expression detached) → **NEVER throws**; falls back + emits a structured diagnostic.
  Every failure point emits a `BindingDiagnostic` (S240_1) to an `IBindingDiagnostics` sink: **diagnostics
  ≠ control-flow** — the subscriber gets information, never control. Default sink is NO-OP in release
  (opt-in; "the receipt is on them"). One channel, two consumers (VM + view, via S250_1). Static binding is
  the rule (per-binding path validated against a declared root type via S032–S039); dynamic-root binding is
  the documented, Strict-excludable escape hatch. Compile-time coverage ratio (S826_1) proves the static
  guarantee holds at scale (e.g. a 500k-line codebase).
- Consequences: Fail-fast on authoring bugs (caught at startup/build, not years later); graceful
  degradation on runtime data outcomes; a programmable, testable diagnostics channel. The record is the
  S726 (Sprint 15) diagnostics-channel specialization.

## ADR-017 — v2-as-v1: this project is the production first version, not a POC
- Status: ACCEPTED (user decision, supersedes POC framing)
- Context: The term "POC" is historical (the repo was named VamlPOC before the roadmap). It stopped being
  a POC before S001 — it is v1 built at v2 quality ("version 2 as our first version"). Sprint 12's original
  "open a separate production repo and port the POC" framing is invalid under this decision.
- Decision: The code under this repo IS the product — v1 at v2 quality. No throwaway-first, no "port core
  to a production repo later." Sprint 12 (S480–S486) hardens and packages the repo *in place*; the "open
  production repo / port" steps dissolve into that hardening. Dev contract is professional commercial
  quality from the start.
- Consequences: Every decision is production-quality from day one (ADR-015 icons, ADR-016 bindings); roadmap
  wording updated to "v1" not "POC"; the S949 sample-app worked example is "the sample app," not "the POC app."

## ADR-018 — Lock governance: ONLY the human architect approves any lock; locks are never hidden
- Status: ACCEPTED (operative project contract; injected at Sprint 3.5)
- Context: The project is lockless-first (render thread + UI/work threads + per-thread change ring, ADR-002/ADR-003).
  During Sprint 3.5 planning, the intern-pool design briefly framed a process-global pool whose pointer-identity
  shortcut would have forced a global mutex on every insert. Analysis showed (a) pointer-identity is not how this
  codebase compares today (PropertyId::operator== is content), (b) it would serialize a path that should be
  lock-free in practice, and (c) it added deadlock surface. The user (3M+ lines of lockless programming) mandates:
  locks only when they cannot be avoided, and always visible so callers can plan around them. Hiding a lock from a
  user does not remove the user's responsibility for a sound system — it makes their job harder.
- Decision: **ONLY the human architect may approve ANY use of a lock/mutex/semaphore/etc.** in this codebase.
  An agent/LLM introducing a lock must (a) surface it as an explicit review item with rationale (why it cannot be
  avoided), (b) obtain the human architect's approval, and (c) mark the lock site with a searchable comment naming
  the approval. **Locks are never hidden:** every cross-thread lock is declared in the public/docs surface so
  callers can plan around it. **Standing pre-approved lock:** the S037/S041 per-thread ChangeQueue pending-queue
  mutex (genuinely cross-thread marshalling, already user-visible). All other locks require the approval gate.
- Consequences: The intern subsystem (S141/S140_1/S140) is THREAD-LOCAL + LOCKLESS by design — zero new locks in
  Sprint 3.5; pointer-identity is rejected in favor of content equality. S143's mutex relocation is executed under
  this approval (it is the standing pre-approved lock, moved, not new). S145's object pool is thread-affine
  (S037) and therefore needs NO lock — distinct from the rejected process-global string-pool framing. Future locks
  (S620 async layout, etc.) require the same approval gate. Recorded in the roadmap GUARD RAILS + this log.

## ADR-019 — CPU/GPU line of responsibility (frame-critical contract)
- Status: ACCEPTED (user decision; architect codified)
- Context: The project's stated goal is "as much in the GPU as possible" — all frames are the feat of the
  GPU (Vulkan retained-data, GPU-driven), not the CPU; we push changes through pipelines to the GPU, with
  retained resources, calm CPU, and explicit sync. But "everything in the GPU" is a category error unless
  the line between what the CPU *must* do and what the GPU *does* is defined without assumption. Analysis
  established the physics: serial-dependent, live-tree, decide-things work is CPU; flat independent
  transforms of KNOWN arrays is GPU.
- Decision (the line, stated explicitly and binding):
  - **CPU OWNS (permanent, never moves to GPU):** the scene graph + parent pointers; inheritance
    resolution (walk-up effective-value pulls); cascade/layout DECISIONS (measure→arrange dependency
    chains); change coalescing (ChangeQueue/ChangeRecorder — the change→delta factory); and
    pipeline-BUILDING — flattening resolved effective state into POD arrays (the sole hand-off).
  - **GPU OWNS (all per-primitive, per-frame rendering of KNOWN structures):** shaders, compute,
    vertex/instance buffers, retained resources, GPU-driven dispatch — driven exclusively by the flat
    data the CPU produces.
  - **THE FENCE (the only bridge):** the flattened pipeline buffers the CPU produces are the sole
    hand-off to the GPU. The GPU NEVER touches the live scene graph and never re-derives inheritance or
    cascade decisions.
  - **This ADR explicitly DOES NOT use the GPU to do what the CPU must do** (inheritance walks, cascade/
    dependency decisions, live-tree structure), **and there is NO future step to change that** — a
    later step must not "move" inheritance/cascade decisions to the GPU; it may only push more of the
    *flattened output* (e.g. compute) to the GPU.
  - **Operational CPU-cost model:** the normal (unchanged) frame is CPU-nearly-idle + GPU-everything;
    a change-driven cascade is the ONLY CPU wake-up and must be CPU-optimized (coalescing, S141/S142
    block-resident store, S143/S145 pool).
- Consequences: This framework's CPU-side property store + cascade stays exactly where it is and is
  optimized as CPU (S142 onward). Inheritance/cascade *decisions* are never a GPU target (category
  error: serial, tree, live state). The pipeline buffers the CPU flattens are the definition of "the
  pipeline" in the project's governing render principle (ADR-012), cargo of GPU-DRIVEN-PRINCIPLE.md.
  Recorded NO-GAP: no future step reverses this line without an ADR revision by the human architect.

## ADR-020 — Allocator policy (Sprint 3.5 discipline; to be finalized at S722)
- Status: ACCEPTED (recorded at S147; FINALIZATION scheduled at S722)
- Context: Before the renderer (S210/S211) and binding engine (S240+) are built on the hot paths, Sprint
  3.5 (S140–S147) had to eliminate the two orthogonal sources of heap churn in the shipped paths: (1)
  OBJECT churn — per-object make_unique<Impl>() + per-node unordered_map lifts; (2) STRING churn —
  transient std::string(id.name()) materialized per lookup. The retrofit removed both by a token-keyed
  (string_view) CONTENT-keyed SIMD probe store (THREAD-LOCAL, LOCKLESS — ADR-018) + a thread-local
  retain-forever block pool (the object-side half, S145) + interned/string_view keys. This ADR records
  the standing allocation/ownership discipline that resulted, so future work (S624 arena/element pool,
  S626 multi-thread scale-out, S722 finalization) inherits it as a contract rather than re-deriving it.
- Decision (the standing discipline, codified):
  - **Content-keyed registries, never pointer-identity.** NameTable/intern lookups compare by CONTENT
    (SIMD full compare by value), NOT by pointer/address — a caller's address is never a usable
    pre-check (their bytes are not in the pool), and cross-thread interned views are compared by
    content only. The pointer-identity == premise was REJECTED (it forced a global lock and is not how
    this codebase compares today, ADR-018).
  - **`vaml::intern(string_view) -> string_view`** is a RETAINED-FOREVER THREAD-LOCAL pool — HIT returns
    the existing view (content-dedup), MISS retains+inserts+returns a new view; retained for the life of
    the interning thread, once in always there, never removed, never relocated. USE ONLY for bounded
    vocabulary + parsed document text. WARNING (stated): persistent retention is unbounded and
    reclaimed-never per thread — do NOT intern unbounded or unpredictable-valued data.
  - **Thread-local LOCKLESS object pool** (`vaml::detail::ObjectPool`) — thread-affine per S037/ADR-018,
    so it needs NO lock; class-scoped operator new/delete beneath the unchanged unique_ptr ownership;
    dole from blocks, recycle to a free-list, never delete; opt-in master_destroy_all. RECYCLE == SLAB
    REUSE, NOT STATE CARRYOVER (the destructor tears down internal state normally; only the object's own
    slab bytes are reused).
  - **HeapStats on monotonic growth ONLY** — the `vaml::heap_allocation_count()/heap_allocation_bytes()`
    steady-state counter is funneled on the VAML-owned monotonic growth paths (InternStore arena/entry
    growth + ObjectPool block spill), never recycle/dedup-hit, so steady state is provably FLAT (feeds
    S628).
  - **Cross-thread discipline:** cross-thread transfer carries LITERALS / OWNED STRINGS, NEVER interned
    views (an interned view is valid only on the thread that interned it). The genuinely cross-thread
    datum is the ChangeQueue pending-queue (its mutex is the sole kept, approved lock — ADR-018).
- Consequences:
  - **Feeds S722** — this policy is FINALIZED as the allocator-policy ADR at S722 (per the roadmap).
  - **Feeds S624** — the per-frame arena allocator + element pool + the re-scheduled "children slab"
    MUST stay thread-affine + lockless, mirroring the ObjectPool pattern (recorded in the S624 roadmap
    note + the S145 NO-GAP record).
  - **Feeds S626** — for thread-vs-render ring scale-out (multiple UI threads, copy-on-write hot nodes),
    copy-on-write hot nodes MUST stay thread-affine; cross-thread transfer carries literals / owned
    strings, NEVER interned views.
  - **Evolved at ADR-022 (Sprint 11df):** on the `DependencyObject` STORE path the content-keyed SIMD
    `string_view` property store is superseded by a numeric ASSIGNED-id store (4-byte `(owner16<<16)|slot16`,
    one integer SIMD compare per ≤8 slots). Ids remain content-derived and ASSIGNED (never pointer-identity,
    never hashed — injective pair→id), so this ADR's content-keyed / no-pointer-identity / no-hidden-lock
    principles still hold; only the store encoding evolves (string SIMD compare → integer compare).
- **LOCK GOVERNANCE ADR-018 reaffirmed (Sprint 3.5 accounting, recorded at S147):** Sprint 3.5
  (S140–S147) added **ZERO new locks** by design — the intern subsystem (S141/S140_1/S140) is
  thread-local lockless, S145's object block pool is thread-local + lockless (thread-affine per S037,
  needs NO lock), S146's HeapStats is a relaxed atomic (no mutex), and the ONLY lock action across the
  sprint was **S143's relocation of the standing pre-approved S037/S041 ChangeQueue mutex** (moved, NOT
  created). Any future lock (e.g. S620 async layout) requires the same human-architect approval gate
  (ADR-018).

## ADR-021 — CONSUMER-APP PATTERN (S220)
- Status: ACCEPTED (recorded at S220)
- Context: Sprint 5a (S220) deletes the two throwaway POC harnesses (`VamlPOC/`,
  `VamlPOC-linux/`) and replaces them with `vaml_viewer/` (Windows) +
  `vaml_viewer-linux/` (Linux) as the SINGLE official consumer app — the S175
  live-host + dogfood role. Until now every consumer harness (the POCs) fought
  the temptation to reach from a demo app INTO a library's private `.cpp`
  implementation instead of consuming the public surface. With the viewer
  becoming a long-lived, Sprint-5a+ growth surface (CLI, reload, pan/zoom,
  render), the boundary between "the app" and "the library" must be a recorded,
  enforceable contract — not an informal habit.
- Decision (the pattern, stated explicitly and binding):
  - **A consumer app uses ONLY the public surface of the VAML libraries.** It
    includes ONLY from the public include roots — `src/core/include`,
    `src/vulkan/include`, `src/presentation/include` — i.e. headers under
    `include/vaml/<lib>/...`. It MUST NOT include an internal implementation
    header (`src/<lib>/src/...`) and MUST NOT reach into a library's private
    symbols or its `vaml::detail` space.
  - **The app links the BUILT libraries** (static archives / import libs, or CMake
    targets whose interfaces are PUBLIC). It does not compile library `.cpp`
    files, and it does not re-implement library internals.
  - **The app owns its own `main()`** and its own composition of library objects.
    It does not depend on a library-owned `main`/entry and it does not use a
    mock-ICD/backdoor seam to "test around" a real surface. (The headless
    testing harness lives in the library's own test suite, NOT in the app.)
  - **The app sits ABOVE the library facade.** It consumes the same public
    Category-1 surface a third-party customer would (vaml-core's version API
    today; vaml-vulkan / vaml-presentation public surfaces from S222 on). This
    preserves the layering + include-surface rule of ADR-011 and the ADR-003
    facade.
- Consequences:
  - **Feeds every Sprint 5a+ viewer-growth token.** S221 (CLI entry), S222
    ("soup-to-nuts" render via `vaml::presentation::VamlRenderer`), S224
    (pan/zoom), S256/S293/S329_1/S369/S409_1, and the S225 refactor gate all
    operate under this rule: the viewer CONSUMES, it never reaches in.
  - **The S225 REFACTOR GATE(S5a) adds a verifiable criterion** (recorded in the
    roadmap): "consumer touches ONLY the public surface" — auditable by grep for
    any `#include` of an internal `src/<lib>/src` header from `vaml_viewer/` /
    `vaml_viewer-linux/`.
  - **The viewer is the legitimated dogfood vehicle.** Because it consumes ONLY
    the public surface, a green viewer build is genuine evidence the public API
    is sufficient (the S175 dogfood goal) — not evidence of private-header
    leakage.
  - **The deleted POCs are not referenced by the library build** (confirmed at
    S220: no `add_subdirectory`), so removing them cannot break the library; the
    historical `build/verify_s201.cmd … verify_s213_1.cmd` scripts that built the
    POCs remain as archived per-step verification records (each documented that
    step's state when the POC existed) and are not re-run; S220 ships its own
    `build/verify_s220.cmd` as the current green.

## ADR-022 — Numeric PropertyId: the composite `(name, ownerType)` identity encoded as a 4-byte ASSIGNED id (11df)
- Status: ACCEPTED (recorded at S1573–S1576; the numeric end-state of the 11s composite identity — NOT a new
  identity, the one 11s ratified, encoded)
- Context: Sprint 11s (S800–S808) ratified the property identity as the composite `(name, ownerType)` — a
  `PropertyId` of two `string_view`s compared by CONTENT (SIMD), NEVER pointer-identity, because the intern
  pool is thread-local (ADR-018) and cross-thread views are content-equal but not pointer-equal. ADR-020 then
  codified "content-keyed registries, never pointer-identity" plus "no hidden locks." That is correct
  semantics, but the hot `DependencyObject` store pays per-lookup interning + content `memcmp` over ≤8 slots,
  and each slot carries a 16-byte name view + a 16-byte owner view. 11de (S1559) ports `PropertyId` as-is.
  A numeric end-state is needed so the store is ONE integer compare per slot while preserving the 11s identity
  EXACTLY.
- Decision (the encoding, stated explicitly and binding):
  - **`PropertyId` is a `uint32_t` `raw = (owner16 << 16) | slot16`**, compile-time-constructed ONLY by
    `make(ObjectID obj, OwnerID owner)` (obj first, mirroring the old `of(name, owner)`); the raw ctor is
    private; `kInvalid = 0xFFFFFFFF`; `operator==` default; `std::hash` = identity on `raw`.
  - **Distinct strong types `struct OwnerID` / `struct ObjectID`** (explicit ctor each, NEVER `using` aliases —
    a `using` gives the compiler no way to catch an arg flip).
  - **Ids are ASSIGNED, never hashed and never pointer-identity:** a build-time generator/verifier tool
    assigns each distinct `(name, owner)` pair a dense `(owner_id, slot_id)`; injectivity is proven (no pair
    aliases a raw, no raw aliases a pair), so there is NO birthday collision and content-equivalence is
    preserved (distinct `(name, owner)` → distinct id).
  - **Owner ids** come from `enum class OwnerIDS : std::uint16_t` (auto-numbered, vaml enumerators only) with
    a `Count` sentinel, and reserved blocks `[0, VAML_LIMIT)` (vaml) / `[VAML_LIMIT, SENTINEL_OWNER)`
    (external/11h) / `SENTINEL_OWNER = 0xFFFF`. `OwnerIDS` is an OPEN 16-bit space — external owners are
    `static_cast<OwnerIDS>(base + k)` values (base relocatable for distributed artifacts), never enumerators;
    no code may assume the enum enumerates all owners (no exhaustive switch, no unbounded owner-indexed table).
  - **The store compares one `uint32_t` per slot** — a single 256-bit `_mm256_cmpeq_epi32` + movemask for ≤8
    slots (sentinel-padded; SSE2/scalar fallback). No `string_view` on the hot slot.
  - **NO runtime `string→id` on the hot path, and NO compatibility bridge.** The migration is a tool-driven
    big-bang landing. The `name↔id` map is BUILT at build time (a static table, incl. XAML/APP + 11h reference
    resolution) and CONSULTED COLD at the registration/parse seam — a table lookup against generated data, NOT
    runtime hashing or interning; property NAMING is not deleted. `runtime string→id` is FORBIDDEN only on the
    HOT store/Set/Get/cascade path; the cold registration/parse seam resolves names→ids once via that table.
    Diagnostics keep a COLD, per-module, bounded `id→name` table (`diagnostic_name(PropertyId)`; unknown id →
    placeholder, never throws on the hot path).
  - **Property-id constants are hierarchy-first** (self-contained struct static; a shared anchor inherited
    ONCE + referenced qualified for the accessor/owner-split anomaly; namespaces for attached/static/11h) with
    the qualify-by-declaring-owner rule (accessor host ≠ owner identity: the `Width` accessor lives on
    `UIElement` but the owner is `FrameworkElement`).
  - **AddOwner = shared identity (Sprint 11dg, S1577–S1582):** ONE `DependencyProperty` id is shared by every
    owner type that AddOwns it — a secondary `(name, ownerType)` maps to the **declarer's** `raw` (NOT a new id),
    carries per-type metadata overrides (`OverrideMetadata` / `GetMetadata(runtimeType)`), and the **numeric** `owner()`→`OwnerID` reports the declarer
    (`PropertyId` carries **no** owner/name `string_view`; owner NAMES live in the registry / cold `id→info`;
    bind by name, not `id.owner()`). The store keys by `raw`, so equal ids ARE one per-object value slot (no store change).
    Registering a duplicate `(name, owner)` or an unexpected id-collision is a hard error; AddOwner is the only
    explicit same-id binding.
  - **Owner-type axis is FULLY numeric; the DP `name_` is retained faithful, seam-only (Amendment — the 11dg
    S1582 complete-ID-registration closure, recorded this session):** `PropertyKey.ownerTypeId_` (a
    `std::string`) is replaced by the numeric `OwnerID` (already carried by `id_.owner()`), so the
    identity/owner axis carries NO `std::string`/`string_view` anywhere; the per-owner metadata store is
    `std::map<OwnerID, PropertyMetadata>`; the owner-type argument to `AddOwner` / `OverrideMetadata` /
    `GetMetadata` is `OwnerID` (the WPF `Type`-identity analogue), and the cold registry key is
    `(std::string name, OwnerID)`. The DP `name_` string is RETAINED as the faithful WPF `DependencyProperty.Name`
    (`DependencyProperty.cs:1135`) — a seam-only projection (parse / `FromName` input / serialize / `Binding.Path`
    / diagnostics), regenerated from the cold id↔name table, NEVER identity/equality/hash (WPF
    `GetHashCode => GlobalIndex`, `DependencyProperty.cs:865`); the runtime `Name`/owner-name accessor S1574
    deleted is RESTORED as that projection (S1574's blanket `.name()`/`.owner()` removal deleted an observable
    WPF member — a fidelity regression reversed here, not by re-storing strings as identity). Grounding: a
    four-library source scan (Microsoft.Xaml.Behaviors, MaterialDesignThemes.Wpf, DotNetProjects.Input.Toolkit
    `WpfToolkit/Input`, gong-wpf-dragdrop; ~1,240 `.cs` files) found ZERO `DependencyProperty.FromName` hot-path
    use and ZERO name-keyed hot lookups — the only DP-`Name` uses are `new Binding(property.Name)` at
    binding-construction and Blend design-time pseudo-property constant compares, both setup seams (translatable
    to `constexpr std::uint32_t` in a translated app), neither a per-get/set/metadata/inheritance check.
  - **ZERO new locks** (ADR-018): compile-time assignment + a single-threaded store; the per-lookup interning
    the store no longer does is NOT replaced by any lock.
- Consequences:
  - **Supersedes the 11s `string_view` `PropertyId` STORE representation** (same identity, numeric encoding);
    the 11s composite `(name, ownerType)` semantics and the pair-keyed `(name, ownerType)` registry + reader
    dotted-key identity remain the AUTHORITY — pinned by an explicit parity test (S1575, S288 `DualPathParity`).
  - **Feeds 11h (S520):** the owner-id reserved blocks + the count-sum onboarding skeleton + relocatable bases
    let vaml and third-party controls share one owner space with no collision (the store treats them identically).
  - **Consistent with ADR-020:** ids are content-derived and ASSIGNED; pointer-identity and hidden locks remain
    rejected; only the store encoding evolves (string SIMD compare → integer compare). ADR-020's content-keyed /
    no-pointer-identity principle still holds on the build-time regen + registry path.
  - **The generator/verifier tool + manifest are permanent build-time codegen**, not scaffolding (no add-then-
    remove); the manifest is the durable pair→id artifact and the single source of the id assignment.
- Tokens: S1573 (name↔id generator + verifier + reporter; manifest; no live edit), S1574 (atomic numeric
  rewire — big-bang, no bridge), S1575 (REFACTOR GATE + HOLDS-pin), S1576 (VIEWER-GROWTH + SURVIVOR);
  `tools/property_id_gen.py`; `src/core/generated/property_id_manifest.tsv`; `build/verify_s1573.cmd` …
  `build/verify_s1576.cmd`. **Extended by Sprint 11dg (S1577–S1582):** the `AddOwner` / `OverrideMetadata`
  shared-identity model + codegen aliases (declarer raw) + registry dup/AddOwner semantics — see 11dg.

## END OF ADR LOG (seed)
