# session-context.md — Sprint S1573_1 (D1a: owner-provenance split + manifest regeneration)

last_command: implementit (S1573_1)
plan_digest: S1573_1 (dep:S1573) — D1a corrective. Extend tools/property_id_gen.py to
            classify each manifest owner by PROVENANCE (product iff the owner-string
            literal is NAMED at any PropertyId::of( site under src/ — literal<->literal OR
            a nonliteral-name site whose OWNER arg is a literal), then assign PRODUCT owners
            densely to [0, N_vaml) (alphabetical within product) and TEST owners densely from
            TEST_BLOCK = next_pow2(N_vaml) upward; regenerate property_id_manifest.tsv
            PRODUCT/TEST-separated by id block. Keeps OwnerIDS a CLEAN product-only enum;
            phantom/test owners become open-space static_cast<OwnerIDS>(TEST_BLOCK+k) values
            at S1574. ADDITIVE (data + tool only; nothing consumes the raws until S1574).
files_touched:
  TOOL:
  - tools/property_id_gen.py            (scan() now also returns owner_scope: owner->set(scope)
                                         for every site whose OWNER arg is a string literal;
                                         NEW next_pow2() + classify_owners(literal_pairs,
                                         owner_scope); assign_ids(literal_pairs, product, test,
                                         test_block) [product->[0,N), test->[TEST_BLOCK,..)];
                                         prove_injective(manifest, product, test, n_vaml,
                                         test_block) adds the split proofs (VAML_LIMIT/
                                         TEST_BLOCK/no-test-in-product-block); self_test adds
                                         PHANTOM_MUST_BE_TEST / PRODUCT_GUARD + TEST_BLOCK==
                                         next_pow2(N_vaml); NEW --classify mode; build_all threads
                                         the split; MODES docstring updated)
  DATA:
  - src/core/generated/property_id_manifest.tsv   (REGENERATED: product owners 0..87,
                                         test owners 128..163; 396 pairs / 124 owners; the raw
                                         ids changed, nothing consumes them until S1574)
  GATE:
  - build/verify_s1573_1.cmd            (NEW — --check determinism/injectivity/split self-test,
                                         --classify audit, SPLIT-CONST grep gate N_vaml=88/
                                         TEST_BLOCK=128, then msvc-debug configure/build/ctest;
                                         ubuntu-clang lane documented for the VM)
  DOC:
  - docs/roadmap.md                     (S1573_1 -> [DONE - both CI lanes green] + CLOSE-OUT)
  - docs/session-context.md             (this file)
build_status:
  S1573_1 GREEN — BOTH CI lanes (from first principles):
    windows-msvc : build/verify_s1573_1.cmd → --check OK + --classify OK + SPLIT-CONST-OK +
                   msvc-debug configure/build warning-as-error clean + ctest 4/4 green (27.5s).
    ubuntu-clang : /mnt/hgfs/VamlPOC python3 tools/property_id_gen.py --check + --classify OK;
                   cmake --preset clang-debug + build + ctest 4/4 green (19.7s) on the VM.
next_step: S1574 (D2 — the atomic rewire) consumes this manifest: enum class OwnerIDS in the
           product-owner manifest order (88 vaml owners, ids 0..87) + Count sentinel + VAML_LIMIT
           (= 88) / SENTINEL_OWNER / TEST_BLOCK (= 128) + open 16-bit space for test owners at
           TEST_BLOCK.. per the provenance split this step now guarantees.
notes:
  - PROVENANCE RULE (opinionated, WPF-faithful): product iff the owner-string literal is named
    at ANY PropertyId::of( site under src/, including nonliteral-name sites whose owner arg is a
    literal. This is what keeps ObservableObject (a real vaml class whose only literal<->literal
    pairs live under test/) in PRODUCT — a strict "literal<->literal only" reading misclassified
    it as test and would create a same-owner product/test raw collision at S1574 (injectivity
    break). ObservableObject → product id 44.
  - N_vaml = 88 (VAML_LIMIT), TEST_BLOCK = next_pow2(88) = 128, 36 test owners at 128..163.
    Manifest is PRODUCT-block then TEST-block separated by id range; the 5-column schema
    (owner,name,owner_id,slot_id,raw) is unchanged (roadmap-faithful); separation is auditable
    via --classify and the id ranges.
  - Report (property_id_nonliteral_report.tsv, 181 sites) + rewrite staging (1206 sites) are
    byte-identical to S1573 (provenance tracking did not alter parsed/nonliteral bucketing).
  - The phantom-owner ban is now a BUILD TEST (self_test PHANTOM_MUST_BE_TEST + the prove_
    injective block_owners==product_set check + verify_s1573_1 SPLIT-CONST), not discipline.
  - NO generated header, NO live call-site edit; ZERO new locks (ADR-018).
