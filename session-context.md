# session-context

last_command: implementit (S1577 dep:S1577_0 - 11dg D1a registry + id plumbing;
             deltas A1, A2, A3, A4, C2 + register_alias two-phase atomicity;
             both CI lanes green from first principles.)

plan_digest: |
  S1577 (dep:S1577_0) - D1a registry + id plumbing (rev-2).
  PropertyId numeric owner()->OwnerID / obj()->ObjectID (inverse of make; no
  string_view; already true from S1574). Deltas executed:
  - C2: DependencyProperty::Register -> DependencyProperty& (non-const, stable node);
        dup (register_key pair AND previously-silent GlobalTable.byId_ id-collision)
        now throw. GlobalTable id-collision documented defensive-only; PropertyRegistry
        byId_ collision loud. Audit: all Register(...) sites are (void)/guarded
        (dp_register_guard via TryGet) - zero by-value bindings, no silent-keep reliance.
  - A1: cold_of stays "manifest -> mint"; sound because mint() short-circuits
        ids_.find(key) (verified) and detail::bind_alias_id writes ids_[owner\0name]=raw.
        bind: existing key ==raw -> no-op; !=raw -> throw (adversarial cold_of-before-alias).
  - A2: bind writes ONLY the reverse ids_ lookup - NO DynInfo push; diagnostics keep
        the DECLARER (manifest row or declarer DynInfo) - WPF OwnerType==declarer.
  - A3 (confirmation, no new lookup code): alias key lives in PropertyRegistry.table_
        ONLY (neither byId_), carrying declarer raw; TryGet(name,secondary) =
        try_find->id() -> GlobalTable.byId_[declarerRaw] -> declarer DP.
  - explicit-id PropertyKey(name,type,ownerTypeId,flags,PropertyId id) ctor sets id_ direct.
  - register_alias(PropertyKey) two-phase atomic: validate (pair absent in table_;
        alias_bind_conflicts false) -> table_.insert -> do NOT touch byId_ ->
        detail::bind_alias_id. Failed call leaves table_ and ids_ unchanged.
  - B4: vaml::detail::bind_alias_id / alias_bind_conflicts (detail, not public member);
        sole writer is register_alias.
  - Authority split: after S1579 the manifest carries alias->declarer (production cold_of
        via manifest hit, no bind); bind_alias_id is runtime-only fallback (tests/pre-S1579).

files_touched:
  - src/core/include/vaml/core/PropertyId.h ; src/core/src/PropertyId.cpp
      (detail::bind_alias_id + detail::alias_bind_conflicts + MintRegistry::bind/conflicts)
  - src/core/include/vaml/core/PropertyKey.h ; src/core/src/PropertyKey.cpp
      (explicit-id ctor)
  - src/core/include/vaml/core/PropertyRegistry.h ; src/core/src/PropertyRegistry.cpp
      (register_alias two-phase atomic)
  - src/core/include/vaml/core/DependencyProperty.h ; src/core/src/DependencyProperty.cpp
      (Register -> DependencyProperty& non-const; dup id-collision -> throw)
  - test/unit/RegistryAlias_s1577_test.cpp (6 cases) ; test/unit/CMakeLists.txt
  - docs/roadmap.md (S1577 [DONE - both CI lanes green] + CLOSURE VERIFIED)
  - progress.md (S1577 block + checkpoint -> next S1578) ; session-context.md (this file)

build_status: |
  BOTH CI LANES GREEN (fresh build from first principles):
  - windows-msvc (msvc-debug): cmake --preset msvc-debug / --build / ctest ->
    100% tests passed, 0 failed out of 4 (vaml-core-tests, vaml-tools-tests,
    vaml-vulkan-tests, vaml-presentation-tests).
  - ubuntu-clang (clang-debug, /mnt/hgfs/VamlPOC on the VM): configure/build/ctest ->
    100% tests passed, 0 failed out of 4.
  - test/unit/RegistryAlias_s1577_test.cpp (6 cases) compiled into vaml-core-tests
    (vaml-core-tests green covers them; binary uses a custom runner w/o doctest CLI
    filtering, so -tc/--test-case are rejected - full ctest is authoritative).
  Note: the msvc build's "CMakeCache directory different" line is a benign
  cygwin-path warning; reconfigure + build completed (478/478) and ctest passed.

next_step: |
  S1578 (Sprint 11dg D1b - DependencyProperty object model), executing the
  S1578 <- B1/B2/B3/B4 deltas: AddOwner / OverrideMetadata (B1 validates forType =
  declarer/subclass/AddOwner) / GetMetadata (B4 owner-chain walk, pin
  collect_owner_chain) / FromName; per-owner metadata map keyed by owner-NAME string
  (plain string map, NOT pair-keyed NameTable) (B2); verify
  PropertyMetadata::{boundType,flags,defaultValue,validate}, PropertyId::find,
  PropertyRegistry::try_id, PropertyId{}==invalid (B3). C1 -> S1580.
  Checkpoint: last = S1577, next = S1578.

notes: |
  - ZERO new locks (ADR-018). NO MINIMAL REAL introduced or resolved.
  - register_alias does NOT insert the alias into either byId_ (PropertyRegistry.byId_
    or GlobalTable.byId_); only table_ + ids_ reverse lookup. That is what makes the
    A3 bridge (alias key.id() == declarer raw -> GlobalTable.byId_) work.
  - No commit (standing directive - commitit outstanding, driver seat is yours).
