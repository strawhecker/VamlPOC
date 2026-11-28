# session-context

- **last_command:** `implementit` (S1579 / dep:S1578_6 — D3 codegen: secondary→declarer raw, ordered aliases, binding table, single source)
- **plan_digest:** rev 7 (finalized). Per-pair committed AddOwner input + cited candidate universe; ONE
  `assign_addowner` pass ⇒ alias table + runtime binding table + declarer-first anchors (single source, no drift);
  `--check` proves alias raw == `cold_of(name, secondary)` raw, byte-identity of every artifact, `parent_of`
  unchanged/acyclic, `CHECK-P1-1` (production 1:1) and `CHECK-FIX-STRUCT` (fixture, structural only);
  `--audit-addowner` five-bucket maximum-proof with both `blocked:*` excluded from `K == S`;
  S1577's `detail::bind_alias_id` demolished (one authority); metadata presence per row; ZERO new locks.
- **files_touched:**
  - tool: `tools/property_id_gen.py` (+ the TWO mode scripts it drives via `build/verify_s1579.cmd`)
  - committed inputs: `src/core/generated/property_id_addowner.tsv` (7 seeded rows),
    `src/core/generated/addowner_candidates.tsv` (620 cited rows),
    `test/unit/generated/property_id_addowner_fixture.tsv` (2 rows, both `MetadataPresence` values)
  - generated artifacts (emitted, byte-checked): `src/core/include/vaml/core/generated/PropertyIdAliasTable.inc`,
    `PropertyAddOwnerBindings.inc`, `PropertyConstants.h`, `PropertyIdManifestCheck.inc`,
    `src/core/generated/PropertyIdManifest.inc` + all `ids_*.inc` fragments (alias anchors),
    `test/unit/generated/PropertyIdAliasFixture.inc`, `test/unit/TestPropertyIds.h`
  - core: `include/vaml/core/PropertyCodec.h` (+ NEW `src/PropertyCodec.cpp`, now the alias-table owner —
    file-local `lookup_alias`, layer-downward), `PropertyId.h`, `PropertyId.cpp`,
    `PropertyRegistry.h`, `PropertyRegistry.cpp`, `DependencyProperty.h`, `DependencyProperty.cpp`,
    NEW `include/vaml/core/PropertyAddOwnerBindings.h`, NEW `src/PropertyAddOwnerBindings.cpp`,
    `src/core/CMakeLists.txt`
  - tests: NEW `test/unit/AddOwnerCodegen_s1579_test.cpp`, `test/unit/CMakeLists.txt`,
    `test/unit/RegistryAlias_s1577_test.cpp` (arms rewritten for the demolition)
  - scripts/docs: NEW `build/verify_s1579.cmd`, `docs/roadmap.md`, `progress.md`, this file
- **build_status:**
  - `windows-msvc`: GREEN — `build/verify_s1579.cmd` ⇒ 344/344, ZERO warnings (`/W4 /WX`), `ctest` 4/4.
  - `ubuntu-clang`: GREEN — from the shared source on the VM's NATIVE filesystem
    (`cmake -S /mnt/hgfs/VamlPOC -B ~/s1579-build --preset clang-debug` ⇒ 608/608, ZERO warnings/errors;
    `ctest` 4/4, serially). NOTE: building the tree ON the hgfs share itself is NOT viable — `vmhgfs-fuse`
    segfaults ninja / `Bus error`s the linker on large mmap writes. Source stays single (the share); only the
    build tree moves to native FS. `ctest -j4` also OOMs on the 3.3 GB VM — run ctest serially.
- **next_step:** `commitit` when the driver calls it. Then S1580: retire the 22 colliding secondary pairs
  (report-anchor-first ⇒ then alias), and drive the remaining candidate universe as owners translate.
- **notes:**
  - Deliberate, recorded amendment to plan D5: a `none` row NEVER consults the metadata factory (D5 said
    "none + non-empty factory throws"). A global factory + a MIXED table would otherwise be unapplicable — the
    per-call collapse N3 identified. `supplied` with no/empty factory still throws, so there is no silent downgrade.
  - Deliberate amendment to D1: the token asks for `(name, declarer, [secondary…])`; the COMMITTED input is
    per-PAIR (one `meta` + one `cite` per WPF call site, since metadata is per call), and `assign_addowner`
    derives the `(name, declarer, [secondary…])` grouping internally — one source, no second input.
  - `PropertyRegistry::register_alias` now derives the PAIR NAME from the id (not the numeric key), resolving the
    S1578_6 declarer-invariant conflict exactly as WPF does (`DependencyProperty.cs:766-769`).
  - Owner ids are POSITIONAL over the sorted set of owner-name literals, so deleting a literal RENUMBERS the tail.
    The S1577 test therefore reuses the existing `S1577BindOwner` / `S1577DeclarerOwner` literals — owner maps are
    byte-identical to HEAD (verified) and NO owner ids moved. Do not introduce or remove owner literals casually.
  - A stale `build/msvc-debug` CMake cache created by a CYGWIN cmake (`/cygdrive/e/...` paths) poisons
    regeneration and produces a bogus `C1001` ICE across a whole target. Builds must use the VS toolchain with a
    native PATH (`build/verify_s1579.cmd` does this). Out-of-scope `export.h` edits were reverted.
