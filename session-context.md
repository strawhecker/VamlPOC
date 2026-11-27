# session-context

last_command: implementit (S1577_0 dep:S1576 - docs/record-only: mark the 11dg S1577
             plan-review RESOLVED (Modify) DONE; record the A2 re-partition + the delta
             ledger into docs/roadmap.md + progress.md; both CI lanes green.)

plan_digest: |
  S1577_0 (dep:S1576) - S1577 plan-review, RESOLVED (Modify). Docs/record only; no code.
  Verdict: Modify (not accept-as-is, not re-plan).
  - §3 Register -> DependencyProperty& : ACCEPTED (current `const DependencyProperty&`
    is the pre-S1577 baseline; flipped at S1577/C2).
  - PropertyId = opaque uint32_t + numeric owner() -> OwnerID / obj() -> ObjectID
    (inverse of make; NO owner/name string_view; names in registry / cold id->info) -
    per ADR-022 (already carries the contract; confirmed already-true at S1574; no ADR edit).
  - A2 RE-PARTITION (recorded, not executed): S1577 = registry + id plumbing;
    S1578 = DependencyProperty object model.
  - DELTA LEDGER (recorded into the docs/roadmap.md token headers as authoritative):
      S1577 <- A1, A3, C2   (A1 cold_of alias-stability; A3 TryGet/ResolveForElement
                             alias key.id()->byId_ bridge; C2 Register returns
                             DependencyProperty& + dup hard error + audit bindings)
      S1578 <- B1, B2, B3, B4 (B1 OverrideMetadata validation; B2 per-owner map keyed by
                             owner-NAME string; B3 confirm PropertyMetadata/PropertyId::find/
                             try_id/invalid; B4 GetMetadata owner-chain walk)
      S1580 <- C1           (wire DependencyObject::Get default resolution ->
                             GetMetadata(runtimeType) + object->owner-type-name path)

files_touched:
  - docs/roadmap.md (S1577_0 -> [DONE - both CI lanes green] + DONE annotation;
    [DELTAS: ...] markers on the S1577 / S1578 / S1580 token headers).
  - progress.md (SPRINT 11dg PLAN-REVIEW (S1577_0) block + checkpoint).
  - session-context.md (this file).

build_status: |
  NO CODE CHANGE - src/ and test/ are byte-identical to the S1576 tree that
  already passed both CI lanes. No recompile required or performed: code identity
  inherits the S1576 dual-CI green. (A stray msvc attempt in the shell failed
  environmentally on vcvars not being initialized - cstdint/cstddef/stdexcept
  not found - and is irrelevant to this step; nothing to build for a docs write.)
  - windows-msvc (msvc-debug): inherits S1576 GREEN (code unchanged).
  - ubuntu-clang (clang-debug): inherits S1576 GREEN (code unchanged).

next_step: |
  S1577 (Sprint 11dg D1a - registry + id plumbing), which executes the
  S1577 <- A1/A3/C2 deltas: PropertyKey explicit-id ctor; PropertyRegistry::
  register_alias (alias pair -> existing id, NOT inserted into byId_);
  TryGet/ResolveForElement bridge alias key.id()->byId_ (A3); Register dup ->
  hard error + returns DependencyProperty& (C2, audit the Register(...) bindings -
  move-only DP); cold_of(name, secondary) returns the alias id when the pair is
  registered and never mints a second id (A1). Checkpoint: last = S1577_0,
  next = S1577.

notes: |
  - Docs/record only this step: NO src/ or test/ file changed. Zero new locks
    (ADR-018). No MINIMAL REAL introduced or resolved.
  - Ground truth confirmed for the record: PropertyId.h is already the opaque
    uint32_t numeric owner()->OwnerID / obj()->ObjectID (inverse of make, no
    string_view) from S1574; DependencyProperty::Register currently returns
    const DependencyProperty& (line 61) - the C2 flip to DependencyProperty& is
    S1577's edit, recorded not made here.
  - ADR-022 already carries the numeric-id contract and is already annotated
    "Extended by Sprint 11dg (S1577-S1582)"; no ADR edit at S1577_0.
