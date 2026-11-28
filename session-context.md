# session-context.md

## last_command
`carry on` → implemented **S1578_6** (D1b-6: the DependencyProperty stores NUMBERS ONLY — `_name`/`ownerTypeId_` deleted; text only at the cold `describe()` edge), which also uncovered and PURGED a codegen phantom-owner defect. Re-verified S1578_5 green after the storage change.

## status_question (S1578_3 — answered previously)
**YES — S1578_3 is DONE**, executed inside `S1578_2` (fold: `AddOwner(OwnerID, PropertyMetadata)` carries `OverrideMetadata` + the numeric `GetMetadata` walk). Roadmap carries `[DONE - DELIVERED IN S1578_2 (fold; Rule 4), both CI lanes green]`; history preserved un-edited.

## plan_digest
S1578_6 contract (roadmap line): `DependencyProperty._name` (string) → the numeric slot; `ownerTypeId_` → `id_.owner()`; the name↔number bijection lives ONLY in generated cold tables (S1578_7 K-V + enum) plus one explicit `describe()`/serializer edge; no string accessor; no string on a hot path.

## next_step
- **S1578_5** and **S1578_6** are both IMPLEMENTED with the **windows-msvc lane GREEN**; the **ubuntu-clang lane re-run is still owed** on the VM (`cd /mnt/hgfs/VamlPOC && cmake --preset clang-debug && cmake --build --preset clang-debug && ctest --preset clang-debug`). Only after that lane is green may either token be flipped to DONE.
- Then **S1578_7** — the codec string↔numeric K-V (`owner-name → OwnerID`, `property-name(+owner) → slot/PropertyId`, `object/type-name → ObjectID`, BOTH directions, `constexpr` cold table, consumed only by the codec/decoder). Note the object model now needs NO name at all, so S1578_7's table is purely a codec/serializer artifact.
- Then **S1579** (codegen: secondary→declarer raw, ordered aliases, the AddOwner binding table) and **S1580/S1581/S1582** (shared declarations + tests + the no-string-interface gate).

## files_touched (this session)
- `src/core/include/vaml/core/DependencyProperty.h` — members reduced to `PropertyMetadata metadata_` + `PropertyId id_` (both `std::string name_` and `OwnerID ownerTypeId_` DELETED); new `ObjectID name_id() const noexcept`, `std::string describe() const`; `owner_type_id()` now documented as `id_.owner()`; private ctor is `DependencyProperty(PropertyMetadata, PropertyId)`; new private `cold_name()`; S1578_6 doc blocks explaining the numbers-only disposition + the "no `name()` accessor" contract.
- `src/core/src/DependencyProperty.cpp` — ctor rewritten (stores the resolved id, no name); `owner_type_id()`/`owner_type_name()` project `id_.owner()`; new `name_id()`, `cold_name()`, `describe()`; `Register` now computes `key.id()`/`key.owner_type_id()` ONCE, passes the id to the node, and enforces a **DECLARER INVARIANT** (id owner != pair owner ⇒ hard error, never a mis-reported owner); `OverrideMetadata`'s `DefaultValueInvalid` message uses `describe()`; both `AddOwner` overloads recover the name via `cold_name()` (cold seam) instead of the deleted member.
- `tools/property_id_gen.py` — **phantom-owner purge**: `collect_owner_literals`' `Owner` naming-convention net now accepts ONLY identifier-shaped literals (`OWNER_IDENT_RE`); regenerated artifacts (`--emit`) so no prose literal can become an owner row.
- `src/core/include/vaml/core/generated/PropertyIdOwnerMap.inc` + `PropertyIdOwnerIdMap.inc` (+ the other generated incs) — regenerated; the two prose "owner" rows (ids 228 et al.: `"S289: InitializeComponent … OwnerClassMismatch"`, this sprint's test title) are GONE.
- `test/unit/NoNameStorage_s1578_6_test.cpp` (NEW, 6 cases) + `test/unit/CMakeLists.txt` (registered with an S1578_6 block comment).
- `build/verify_s1578_6.cmd` (NEW gate: codegen audit + numbers-only source audit + msvc lane).
- `docs/roadmap.md` — S1578_5 status refreshed (windows-msvc re-green; ubuntu owed), S1578_6 status + full DELIVERED note (incl. the phantom purge).
- `progress.md` — new S1578_6 block.
- `session-context.md` (this file).

## build_status
- **windows-msvc** (`build/verify_s1578_6.cmd`): codegen `--check`/`--audit-sites`/`--audit-owners` OK (395 pairs, 274 product / 121 test, N_vaml=88, TEST_BLOCK=128, DYNAMIC_BASE=256); numbers-only source audit OK; configure clean; build warning-as-error (`/W4 /WX /permissive-`) CLEAN (439 targets); **ctest 4/4 — 100% passed**.
- **windows-msvc** (`build/verify_s1578_5.cmd`, re-run after S1578_6): audit OK, **ctest 4/4 — 100% passed**.
- **ubuntu-clang**: NOT run this session (VM lane). Pending for BOTH tokens.

## notes
- Batch-script gotcha (re-confirmed twice): inside a parenthesised `|| (echo … & exit /b n)` group, an unquoted `(`/`)`/`>` in the ECHOED TEXT breaks cmd parsing (`accessor was unexpected at this time`). Keep audit echo text free of `( ) < >`.
- `findstr /C:"name_"` is unusable as a "member deleted" audit: the substring also occurs in `owner_name_of`, and the retired member names are quoted in the S1578_6 provenance comments. Audit the DECLARATION shape (`name_;`, `ownerTypeId_;`) and the old USE shapes (`name_,`, `name_)`) instead.
- The minted (non-manifest) name path: `PropertyId::find` is MANIFEST-ONLY (never consults the mint table) while `cold_of` is idempotent for a minted pair — the S1578_6 test asserts both, so the cold seam's two lookups are pinned rather than assumed.
- `--emit` re-derives owner-only ids by sorted position above the manifest max, so purging phantom literals renumbers some extras. Property rows (owner<<16|slot) are untouched and `--check` proves the map matches; no persisted artifact stores those ids.
