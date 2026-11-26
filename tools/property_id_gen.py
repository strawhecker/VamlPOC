#!/usr/bin/env python3
"""property_id_gen.py -- S1573 permanent build-time name<->id codegen.

A committed, reproducible tool that walks `src/` + `test/`, finds every
`PropertyId::of(...)` call site (after stripping C/C++ comments so the
doc-comment examples at UIElement.cpp:108, FrameworkElement.cpp:24,
FrameworkElement.h:94, PropertyId.h:43, PropertyRegistry.h:91,
BindingExpression.cpp:57 and property_bindable.h:89 are NOT mistaken for
real call sites), and:

  * ASSIGNS every distinct literal `(owner, name)` pair a dense
    `owner_id`/`slot_id`, with `raw = (owner_id << 16) | slot_id`.
    Owners sorted, names sorted per-owner -> fully deterministic.  Ids are
    ASSIGNED, never hashed (no birthday risk).
  * PROVES the assignment injective in-process (no pair aliases a raw, no
    raw aliases a pair -- the `sort | uniq -d`-empty proof).
  * CLASSIFIES literal<->literal call sites (auto-rewritable) vs NON-LITERAL
    sites (`of(name_, ownerTypeId_)`, `of(propView, ownerView)`,
    `of(key, "ObservableObject")`, `of(#NAME, ...)`, ...) and REPORTS the
    latter as the explicit manual reserved-id list.
  * EMITS (modes below) the committed MANIFEST + the non-literal REPORT +
    the un-applied `--rewrite` STAGING transforms.

This tool introduces NO generated header and performs NO live call-site
edit.  The numeric `PropertyId`/`OwnerID`/`ObjectID` and the rewire are
S1574's atomic landing.  S1573 is strictly ADDITIVE.

MODES
  --manifest   regenerate src/core/generated/property_id_manifest.tsv
  --report     regenerate src/core/generated/property_id_nonliteral_report.tsv
  --rewrite    regenerate src/core/generated/property_id_rewrite.staging.tsv
  --classify   print the PROVENANCE split (N_vaml / TEST_BLOCK + the ordered
               product and test owner->id maps) for audit (no file written)
  --check      regenerate all three into memory + byte-diff against the
               committed files (nonzero on drift = determinism guard) and
               run the mis-bucketing + provenance/phantom self-test.

Stdlib only; runs identically on Windows and Linux.
"""

from __future__ import annotations

import argparse
import os
import sys

# --------------------------------------------------------------------------
# Output artifacts (relative to repo root).
# --------------------------------------------------------------------------
MANIFEST_REL = os.path.join("src", "core", "generated", "property_id_manifest.tsv")
REPORT_REL = os.path.join("src", "core", "generated", "property_id_nonliteral_report.tsv")
REWRITE_REL = os.path.join("src", "core", "generated", "property_id_rewrite.staging.tsv")

SCAN_ROOTS = ("src", "test")
SCAN_EXTS = (".h", ".hpp", ".cpp", ".cc", ".cxx", ".inl")

MANIFEST_HEADER = "owner\tname\towner_id\tslot_id\traw\n"
REPORT_HEADER = "path\tscope\tline\targ0\targ1\treason\n"
REWRITE_HEADER = "path\tline\toriginal\toverride\n"


def scope_of(relpath_slash):
    """`product` for src/ (the manual reserved-id list S1574 must honor),
    `test` for test/ (incidental test-local non-literal sites)."""
    return "product" if relpath_slash.startswith("src/") else "test"

# Doc-comment traps that MUST NOT be parsed as call sites (the comment stripper
# is what guarantees this).  Each tuple is (repo-relative path with forward
# slashes, 1-based line, human note).  Asserted absent from parsed sites.
COMMENT_TRAPS = [
    ("src/core/src/UIElement.cpp", 108, "of(name, \"FrameworkElement\") inside //"),
    ("src/core/src/FrameworkElement.cpp", 24, "of(name, \"FrameworkElement\") inside //"),
    ("src/core/include/vaml/core/FrameworkElement.h", 94, "of(name, \"FrameworkElement\") inside //"),
    ("src/core/include/vaml/core/PropertyId.h", 43, "of(name) inside //"),
    ("src/core/include/vaml/core/PropertyRegistry.h", 91, "of(name, ...) inside //"),
    ("src/core/src/BindingExpression.cpp", 57, "of(targetProp_, targetOwner_) inside //"),
    ("src/core/include/vaml/mvvm/property_bindable.h", 89, "of(#Name) inside //"),
]

# Known non-literal call sites that MUST appear in the report (the explicit
# manual reserved-id list).  Each tuple is (repo-relative path with forward
# slashes, 1-based line, note).  Asserted present in the report.
KNOWN_NONLITERAL = [
    ("src/core/src/DependencyProperty.cpp", 476, "of(name_, ownerTypeId_)"),
    ("src/core/src/BindingExpression.cpp", 72, "of(propView, ownerView)"),
    ("src/core/src/BindingExpression.cpp", 84, "of(propView, ownerView)"),
    ("src/core/src/BindingExpression.cpp", 167, "of(forwardKey, \"ObservableObject\")"),
    ("src/core/src/BindingExpression.cpp", 411, "of(leading, \"ObservableObject\")"),
    ("src/core/src/BindingExpression.cpp", 635, "of(key, \"ObservableObject\")"),
    ("src/core/src/ObservableObject.cpp", 104, "of(segment.name, \"ObservableObject\")"),
    ("src/core/src/PropertyRegistry.cpp", 93, "of(stored->name(), stored->ownerTypeId())"),
    ("src/core/src/PropertyRegistry.cpp", 103, "of(stored->name(), stored->ownerTypeId())"),
    ("src/tools/src/parity/DualPathParity.cpp", 360, "of(key, \"FrameworkElement\")"),
    ("src/core/include/vaml/mvvm/property_bindable.h", 100, "of(#NAME, \"ObservableObject\")"),
]


# --------------------------------------------------------------------------
# Low-level scanners (respect C/C++ string + char + raw-string literals).
# --------------------------------------------------------------------------
def scan_string(text, i):
    """Return the index just past the string literal that opens at text[i]=='"'."""
    n = len(text)
    # Raw string literal: R"delim(...)delim"  (detect the 'R' immediately before).
    if i > 0 and text[i - 1] == "R":
        j = i + 1
        k = j
        while k < n and text[k] != "(":
            k += 1
        delim = text[j:k]
        close = ")" + delim + '"'
        idx = text.find(close, k + 1)
        return n if idx == -1 else idx + len(close)
    # Ordinary string (with backslash escapes).
    j = i + 1
    while j < n:
        if text[j] == "\\":
            j += 2
            continue
        if text[j] == '"':
            return j + 1
        j += 1
    return j


def scan_char(text, i):
    """Return the index just past the char literal that opens at text[i]=="'."""
    n = len(text)
    j = i + 1
    while j < n:
        if text[j] == "\\":
            j += 2
            continue
        if text[j] == "'":
            return j + 1
        if text[j] == "\n":
            return j
        j += 1
    return j


def strip_comments(text):
    """Return `text` with every // and /* */ comment body replaced by spaces.

    Offsets and newlines are preserved exactly, so line/column lookups against
    the stripped stream remain valid against the original source.
    """
    n = len(text)
    out = list(text)
    i = 0
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
            while i < n and text[i] != "\n":
                out[i] = " "
                i += 1
        elif c == "/" and nxt == "*":
            out[i] = " "
            out[i + 1] = " "
            j = i + 2
            while j < n:
                if text[j] == "*" and j + 1 < n and text[j + 1] == "/":
                    out[j] = " "
                    out[j + 1] = " "
                    j += 2
                    break
                if text[j] != "\n":
                    out[j] = " "
                j += 1
            i = j
        elif c == '"':
            i = scan_string(text, i)
        elif c == "'":
            i = scan_char(text, i)
        else:
            i += 1
    return "".join(out)


# --------------------------------------------------------------------------
# Call-site extraction.
# --------------------------------------------------------------------------
def split_top_commas(s):
    """Split an argument string at top-level commas (respecting literals/nesting)."""
    parts = []
    depth = 0
    i = 0
    start = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == '"':
            i = scan_string(s, i)
            continue
        if c == "'":
            i = scan_char(s, i)
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            parts.append(s[start:i])
            start = i + 1
        i += 1
    parts.append(s[start:])
    return [p.strip() for p in parts]


def unescape_c_string(body):
    """Decode the common C/C++ string escapes so the manifest stores the value."""
    out = []
    i = 0
    n = len(body)
    simple = {
        "n": "\n", "t": "\t", "r": "\r", "0": "\0", "a": "\a", "b": "\b",
        "f": "\f", "v": "\v", "\\": "\\", '"': '"', "'": "'", "?": "?",
    }
    while i < n:
        c = body[i]
        if c == "\\" and i + 1 < n:
            e = body[i + 1]
            if e in simple:
                out.append(simple[e])
                i += 2
                continue
            if e == "x":
                j = i + 2
                hx = ""
                while j < n and body[j] in "0123456789abcdefABCDEF":
                    hx += body[j]
                    j += 1
                if hx:
                    out.append(chr(int(hx, 16)))
                    i = j
                    continue
            if e in "01234567":
                j = i + 1
                oc = ""
                while j < n and len(oc) < 3 and body[j] in "01234567":
                    oc += body[j]
                    j += 1
                out.append(chr(int(oc, 8)))
                i = j
                continue
            out.append(e)
            i += 2
            continue
        out.append(c)
        i += 1
    return "".join(out)


def literal_value(arg):
    """Return the decoded value iff `arg` is exactly one complete string literal."""
    arg = arg.strip()
    if len(arg) < 2 or arg[0] != '"' or arg[-1] != '"':
        return None
    i = 1
    n = len(arg)
    while i < n:
        if arg[i] == "\\":
            i += 2
            continue
        if arg[i] == '"':
            # The first unescaped closing quote must be the final character.
            if i == n - 1:
                return unescape_c_string(arg[1:-1])
            return None
        i += 1
    return None


def find_calls(stripped):
    """Yield (start_offset, args_string) for each `PropertyId::of(...)` site."""
    import re

    comp = re.compile(r"PropertyId\s*::\s*of\s*\(")
    n = len(stripped)
    for m in comp.finditer(stripped):
        paren = stripped.index("(", m.start())
        depth = 0
        j = paren
        while j < n:
            c = stripped[j]
            if c == '"':
                j = scan_string(stripped, j)
                continue
            if c == "'":
                j = scan_char(stripped, j)
                continue
            if c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        close = j
        yield m.start(), stripped[paren + 1:close]


def line_of(text, offset):
    return text.count("\n", 0, offset) + 1


def relpath(root, path):
    return os.path.relpath(path, root).replace(os.sep, "/")


def iter_source_files(root):
    files = []
    for sub in SCAN_ROOTS:
        base = os.path.join(root, sub)
        if not os.path.isdir(base):
            continue
        for dirpath, _dirnames, filenames in os.walk(base):
            for fn in filenames:
                if fn.endswith(SCAN_EXTS):
                    files.append(os.path.join(dirpath, fn))
    files.sort(key=lambda p: relpath(root, p))
    return files


# --------------------------------------------------------------------------
# Scan -> (literal_pairs, report_rows, sites_count, raw_sites_count, owner_scope)
# --------------------------------------------------------------------------
def scan(root):
    literal_pairs = set()
    report_rows = []
    parsed_sites = 0
    nonliteral_sites = 0
    raw_sites_count = 0
    # owner -> set(scope) for every site whose OWNER arg (arg1) is a single
    # string literal, REGARDLESS of whether the name arg is literal.  This is
    # the PROVENANCE map: an owner named anywhere under `src/` is `product`.
    owner_scope = {}

    for path in iter_source_files(root):
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        rp = relpath(root, path)
        scope = scope_of(rp)
        raw_sites_count += text.count("of(")  # loose upper-bound sanity only

        stripped = strip_comments(text)
        for start, args_str in find_calls(stripped):
            parsed_sites += 1
            line = line_of(stripped, start)
            parts = split_top_commas(args_str)

            if len(parts) < 2:
                nonliteral_sites += 1
                a0 = parts[0] if parts else ""
                report_rows.append((rp, scope, line, _clean(a0), "", "arg-count"))
                continue

            a0, a1 = parts[0], parts[1]
            v0 = literal_value(a0)
            v1 = literal_value(a1)

            # PROVENANCE: record the owner's scope whenever the owner is named
            # by a string literal (works for literal<->literal AND
            # nonliteral-name sites like of(#NAME, "ObservableObject")).
            if v1 is not None:
                owner_scope.setdefault(v1, set()).add(scope)

            if v0 is not None and v1 is not None:
                # literal <-> literal : a real (owner=v1, name=v0) pair.
                literal_pairs.add((v1, v0))
            else:
                nonliteral_sites += 1
                if v0 is None and v1 is None:
                    reason = "nonliteral-both"
                elif v0 is None:
                    reason = "nonliteral-name"
                else:
                    reason = "nonliteral-owner"
                report_rows.append((rp, scope, line, _clean(a0), _clean(a1), reason))

    report_rows.sort(key=lambda r: (r[0], r[2]))
    return (
        literal_pairs,
        report_rows,
        parsed_sites,
        nonliteral_sites,
        raw_sites_count,
        owner_scope,
    )


def _clean(s):
    """Make a fragment safe for a single TSV field (no tabs/newlines)."""
    return " ".join(s.replace("\t", " ").split())


# --------------------------------------------------------------------------
# Owner provenance classification (D1a).
# --------------------------------------------------------------------------
def next_pow2(n):
    """Smallest power of two >= n (1 for n <= 1).  The TEST_BLOCK step."""
    if n <= 1:
        return 1
    return 1 << (n - 1).bit_length()


def classify_owners(literal_pairs, owner_scope):
    """Split manifest owners into PROVENANCE classes (D1a).

    An owner is `product` iff its owner-string literal is NAMED at any
    `PropertyId::of(...)` site found under `src/` (literal<->literal OR a
    nonliteral-name site whose OWNER arg is a literal, e.g.
    `of(#NAME, "ObservableObject")` / `of(forwardKey, "ObservableObject")`).
    Otherwise it is `test`.  Only owners that appear in a literal<->literal
    pair get a manifest row, so classification is drawn from that universe.

    Returns (product_sorted, test_sorted, n_vaml, test_block).
    """
    pair_owners = {owner for owner, _name in literal_pairs}
    product = sorted(
        o for o in pair_owners if "product" in owner_scope.get(o, set())
    )
    product_set = set(product)
    test = sorted(o for o in pair_owners if o not in product_set)
    n_vaml = len(product)
    test_block = next_pow2(n_vaml)
    return product, test, n_vaml, test_block


# --------------------------------------------------------------------------
# Assignment + injectivity proof.
# --------------------------------------------------------------------------
def assign_ids(literal_pairs, product, test, test_block):
    """Assign owner ids by PROVENANCE (D1a).

    PRODUCT owners -> dense [0, N_vaml) (alphabetical within the product set).
    TEST    owners -> dense from TEST_BLOCK (= next_pow2(N_vaml)) upward.
    Product owners occupy the full [0, N_vaml) block; test owners start at the
    next power-of-two boundary so the two never alias (injectivity).
    """
    owner_id_of = {}
    for idx, owner in enumerate(product):
        owner_id_of[owner] = idx
    for k, owner in enumerate(test):
        owner_id_of[owner] = test_block + k

    manifest = []  # (owner, name, owner_id, slot_id, raw)
    for owner in product + test:
        names = sorted({name for (o, name) in literal_pairs if o == owner})
        for slot_id, name in enumerate(names):
            oid = owner_id_of[owner]
            raw = (oid << 16) | slot_id
            manifest.append((owner, name, oid, slot_id, raw))
    manifest.sort(key=lambda r: (r[2], r[3]))
    return manifest


def prove_injective(manifest, product, test, n_vaml, test_block):
    """Prove pair<->raw is a bijection (the sort|uniq -d-empty proof)."""
    raws = [row[4] for row in manifest]
    pairs = [(row[0], row[1]) for row in manifest]

    dup_raw = sorted({r for r in raws if raws.count(r) > 1})
    if dup_raw:
        raise SystemExit(
            "INJECTIVITY FAIL: raw id(s) alias multiple pairs: %r" % (dup_raw,)
        )
    dup_pair = sorted({p for p in pairs if pairs.count(p) > 1})
    if dup_pair:
        raise SystemExit(
            "INJECTIVITY FAIL: pair(s) alias multiple rows: %r" % (dup_pair,)
        )
    if len(set(raws)) != len(pairs):
        raise SystemExit(
            "INJECTIVITY FAIL: %d raws vs %d pairs" % (len(set(raws)), len(pairs))
        )
    # 16-bit field bound (the S1574 space proof).
    for owner, name, oid, slot_id, _raw in manifest:
        if oid >= 65536:
            raise SystemExit("SPACE FAIL: owner_id %d overflow (owner=%r)" % (oid, owner))
        if slot_id >= 65536:
            raise SystemExit("SPACE FAIL: slot_id %d overflow (owner=%r)" % (slot_id, owner))

    # --- D1a provenance-split proofs -------------------------------------
    if test_block != next_pow2(n_vaml):
        raise SystemExit(
            "SPLIT FAIL: TEST_BLOCK %d != next_pow2(N_vaml=%d)=%d"
            % (test_block, n_vaml, next_pow2(n_vaml))
        )
    owner_id_of = {}
    for owner, _name, oid, _sid, _raw in manifest:
        owner_id_of.setdefault(owner, oid)

    product_set = set(product)
    test_set = set(test)
    for owner in product:
        if owner_id_of[owner] >= n_vaml:
            raise SystemExit(
                "SPLIT FAIL: product owner %r id %d not < VAML_LIMIT %d"
                % (owner, owner_id_of[owner], n_vaml)
            )
    for owner in test:
        if owner_id_of[owner] < test_block:
            raise SystemExit(
                "SPLIT FAIL: test owner %r id %d not >= TEST_BLOCK %d"
                % (owner, owner_id_of[owner], test_block)
            )
    # The block [0, N_vaml) must be EXACTLY the product set -- no test/phantom
    # owner may appear in the product block (the roadmap's phantom-owner ban).
    block_owners = {
        owner for owner, oid in owner_id_of.items() if 0 <= oid < n_vaml
    }
    if block_owners != product_set:
        raise SystemExit(
            "SPLIT FAIL: [0,VAML_LIMIT) owners != product set; leaked/absent: %r"
            % (sorted(block_owners ^ product_set),)
        )
    stray_test_in_block = {o for o in test_set if 0 <= owner_id_of[o] < n_vaml}
    if stray_test_in_block:
        raise SystemExit(
            "SPLIT FAIL: test owner(s) in product block: %r"
            % (sorted(stray_test_in_block),)
        )


# --------------------------------------------------------------------------
# Render helpers (deterministic).
# --------------------------------------------------------------------------
def render_manifest(manifest):
    lines = [MANIFEST_HEADER]
    for owner, name, oid, slot_id, raw in manifest:
        lines.append("%s\t%s\t%d\t%d\t%d\n" % (owner, name, oid, slot_id, raw))
    return "".join(lines)


def render_report(report_rows):
    lines = [REPORT_HEADER]
    for rp, scope, line, a0, a1, reason in report_rows:
        lines.append("%s\t%s\t%d\t%s\t%s\t%s\n" % (rp, scope, line, a0, a1, reason))
    return "".join(lines)


def render_rewrite(root, literal_sites):
    """`of("X","Y") -> Owner::Name` transforms, staging only (un-applied)."""
    rows = []
    for rp, line, original, owner, name in literal_sites:
        override = "%s::%s" % (owner, name)
        rows.append((rp, line, _clean(original), _clean(override)))
    rows.sort(key=lambda r: (r[0], r[1]))
    lines = [REWRITE_HEADER]
    for rp, line, original, override in rows:
        lines.append("%s\t%d\t%s\t%s\n" % (rp, line, original, override))
    return "".join(lines)


def collect_literal_sites(root):
    """All literal<->literal call sites (for the rewrite staging file)."""
    sites = []
    for path in iter_source_files(root):
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        rp = relpath(root, path)
        stripped = strip_comments(text)
        for start, args_str in find_calls(stripped):
            parts = split_top_commas(args_str)
            if len(parts) < 2:
                continue
            v0 = literal_value(parts[0])
            v1 = literal_value(parts[1])
            if v0 is not None and v1 is not None:
                line = line_of(stripped, start)
                # Exact source span of the call (compact whitespace to one line).
                original = stripped[start:].split(")", 1)[0]
                original = "PropertyId::of(" + args_str + ")"
                sites.append((rp, line, original, v1, v0))
    return sites


# --------------------------------------------------------------------------
# Self-test (mis-bucketing guard).
# --------------------------------------------------------------------------
# Owners that MUST be classified `test` (the forbidden phantom/product-leak
# class the roadmap names: test-local + `::`-scoped + `vaml::`-fake owners).
PHANTOM_MUST_BE_TEST = [
    "TestOwner", "ownerA", "ownerB", "S091_Owner", "S092_Owner", "S142Owner",
    "StringMaker", "LocalOwner_B", "::Foo", "vaml::Button", "vaml::Controls",
    "vaml::Foo", "vaml::Panel", "vaml::Slider", "vaml::StackPanel",
]
# Owners that MUST be classified `product` (real vaml classes named under src/,
# incl. ObservableObject whose only literal<->literal pairs are test-side).
PRODUCT_GUARD = [
    "FrameworkElement", "UIElement", "ObservableObject", "Control", "Window",
    "Button", "Grid", "Panel", "TextBlock", "Shape", "Border", "Canvas",
    "Application", "AutomationProperties",
]


def self_test(root, manifest, report_rows, parsed_sites, nonliteral_sites,
              n_vaml, test_block):
    problems = []

    # (a) every parsed site is bucketed exactly once.
    literal_rows = len(manifest)
    # parsed_sites counts call sites; literal_rows counts DISTINCT pairs, so
    # literal sites >= literal_rows.  We assert the bucket equation on SITES.
    literal_sites = collect_literal_sites(root)
    if parsed_sites != len(literal_sites) + nonliteral_sites:
        problems.append(
            "bucket mismatch: parsed=%d literal_sites=%d nonliteral=%d"
            % (parsed_sites, len(literal_sites), nonliteral_sites)
        )

    # (b) manifest tokens are plain string-literal values (no code tokens leaked).
    for owner, name, _oid, _sid, _raw in manifest:
        for tok in (owner, name):
            if not tok:
                problems.append("empty literal token in manifest")
            for bad in ("(", ")", "->", "#", '"', ","):
                if bad in tok:
                    problems.append(
                        "manifest token %r from %r looks non-literal (%r)"
                        % (tok, (owner, name), bad)
                    )

    # (c) the known non-literal sites are present in the report.
    report_keys = {(rp, line) for rp, scope, line, *_ in report_rows}
    for rp, line, note in KNOWN_NONLITERAL:
        if (rp, line) not in report_keys:
            problems.append("known non-literal MISSING from report: %s:%d (%s)" % (rp, line, note))

    # (d) the doc-comment traps are NOT parsed as sites.
    parsed_keys = {(rp, line) for rp, scope, line, *_ in report_rows}
    for rp, line, note in COMMENT_TRAPS:
        if (rp, line) in parsed_keys:
            problems.append("COMMENT TRAP parsed as site: %s:%d (%s)" % (rp, line, note))

    # (e) ADDITIVE: this step emits TSV only - NO generated header leaked.
    gen_dir = os.path.join(root, "src", "core", "generated")
    if os.path.isdir(gen_dir):
        for fn in os.listdir(gen_dir):
            if fn.endswith((".h", ".hpp", ".cpp", ".cc", ".cxx", ".inl")):
                problems.append("ADDITIVE FAIL: generated source header leaked: %s" % fn)

    def _read(rel):
        with open(os.path.join(root, *rel.split("/")), "r", encoding="utf-8",
                  errors="replace") as fh:
            return fh.read()

    # (f) ADDITIVE: PropertyId.h is STILL the string-pair of(name, owner).
    propid = _read("src/core/include/vaml/core/PropertyId.h")
    if "of(std::string_view name" not in propid:
        problems.append("ADDITIVE FAIL: PropertyId.h no longer the string-pair of(name,owner)")
    for numeric in ("uint32_t", "OwnerID", "ObjectID", "OwnerIDS"):
        if numeric in propid:
            problems.append("ADDITIVE FAIL: numeric token %r leaked into PropertyId.h" % numeric)

    # (g) The --rewrite staging output is UN-APPLIED: live call sites remain.
    fe = _read("src/core/src/FrameworkElement.cpp")
    if "PropertyId::of(" not in fe:
        problems.append("ADDITIVE FAIL: FrameworkElement.cpp live call sites rewritten (staging applied?)")

    # (h) the explicit manual reserved-id list (product scope) is present + short.
    product_rows = [r for r in report_rows if r[1] == "product"]
    if not product_rows:
        problems.append("REPORT FAIL: no product reserved-id rows")

    # (i) D1a PROVENANCE SPLIT: TEST_BLOCK == next_pow2(N_vaml).
    if test_block != next_pow2(n_vaml):
        problems.append(
            "SPLIT FAIL: TEST_BLOCK %d != next_pow2(N_vaml=%d)" % (test_block, n_vaml)
        )

    owner_id_of = {}
    for owner, _name, oid, _sid, _raw in manifest:
        owner_id_of.setdefault(owner, oid)

    # (j) the phantom/test owners MUST NOT appear in the product block, and any
    # phantom preset present in the manifest must sit at >= TEST_BLOCK.
    for owner in PHANTOM_MUST_BE_TEST:
        oid = owner_id_of.get(owner)
        if oid is None:
            continue
        if 0 <= oid < n_vaml:
            problems.append(
                "PHANTOM LEAK: test owner %r sits in product block (id %d < %d)"
                % (owner, oid, n_vaml)
            )
        if oid < test_block:
            problems.append(
                "PHANTOM LEAK: test owner %r id %d < TEST_BLOCK %d"
                % (owner, oid, test_block)
            )

    # (k) the product guards MUST be in the product block.
    for owner in PRODUCT_GUARD:
        oid = owner_id_of.get(owner)
        if oid is None:
            problems.append("PROVENANCE FAIL: expected product owner %r absent" % owner)
        elif oid >= n_vaml:
            problems.append(
                "PROVENANCE FAIL: %r id %d not in product block [0,%d)"
                % (owner, oid, n_vaml)
            )

    if problems:
        for p in problems:
            sys.stderr.write("SELFTEST FAIL: %s\n" % p)
        raise SystemExit(3)


# --------------------------------------------------------------------------
# Modes.
# --------------------------------------------------------------------------
def write_artifact(root, rel, content):
    dst = os.path.join(root, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(content)


def diff_artifact(root, rel, content):
    dst = os.path.join(root, rel)
    if not os.path.isfile(dst):
        return "MISSING committed artifact: %s" % rel
    with open(dst, "r", encoding="utf-8", newline="") as fh:
        on_disk = fh.read()
    if on_disk != content:
        # Show first differing line for diagnosis.
        a = on_disk.splitlines()
        b = content.splitlines()
        for idx in range(max(len(a), len(b))):
            la = a[idx] if idx < len(a) else "<eof>"
            lb = b[idx] if idx < len(b) else "<eof>"
            if la != lb:
                return (
                    "DRIFT in %s at line %d:\n  committed: %r\n  generated: %r"
                    % (rel, idx + 1, la, lb)
                )
        return "DRIFT in %s (length differs)" % rel
    return None


def build_all(root):
    (
        literal_pairs,
        report_rows,
        parsed_sites,
        nonliteral_sites,
        _raw,
        owner_scope,
    ) = scan(root)
    product, test, n_vaml, test_block = classify_owners(literal_pairs, owner_scope)
    manifest = assign_ids(literal_pairs, product, test, test_block)
    prove_injective(manifest, product, test, n_vaml, test_block)
    literal_sites = collect_literal_sites(root)
    return (
        manifest,
        report_rows,
        literal_sites,
        parsed_sites,
        nonliteral_sites,
        product,
        test,
        n_vaml,
        test_block,
    )


def main(argv):
    ap = argparse.ArgumentParser(description="S1573 name<->id codegen")
    ap.add_argument("--root", default=None, help="repo root (default: parent of this script)")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--manifest", action="store_true")
    g.add_argument("--report", action="store_true")
    g.add_argument("--rewrite", action="store_true")
    g.add_argument("--classify", action="store_true")
    g.add_argument("--check", action="store_true")
    args = ap.parse_args(argv)

    root = args.root or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    root = os.path.abspath(root)

    (
        manifest,
        report_rows,
        literal_sites,
        parsed_sites,
        nonliteral_sites,
        product,
        test,
        n_vaml,
        test_block,
    ) = build_all(root)

    if args.classify:
        sys.stdout.write(
            "classify: N_vaml=%d (VAML_LIMIT), TEST_BLOCK=%d (next_pow2), "
            "product=%d, test=%d\n" % (n_vaml, test_block, len(product), len(test))
        )
        sys.stdout.write("PRODUCT owners (id < %d):\n" % n_vaml)
        for idx, owner in enumerate(product):
            sys.stdout.write("  %3d  %s\n" % (idx, owner))
        sys.stdout.write("TEST owners (id >= %d):\n" % test_block)
        for k, owner in enumerate(test):
            sys.stdout.write("  %3d  %s\n" % (test_block + k, owner))
        return 0

    if args.manifest:
        write_artifact(root, MANIFEST_REL, render_manifest(manifest))
        sys.stdout.write("manifest: %d pairs, %d owners\n" % (len(manifest), len({r[0] for r in manifest})))
        return 0

    if args.report:
        write_artifact(root, REPORT_REL, render_report(report_rows))
        sys.stdout.write("report: %d non-literal sites\n" % len(report_rows))
        return 0

    if args.rewrite:
        write_artifact(root, REWRITE_REL, render_rewrite(root, literal_sites))
        sys.stdout.write("rewrite staging: %d auto-rewritable sites\n" % len(literal_sites))
        return 0

    # --check : determinism diff + self-test.
    self_test(root, manifest, report_rows, parsed_sites, nonliteral_sites,
              n_vaml, test_block)
    problems = []
    problems.append(diff_artifact(root, MANIFEST_REL, render_manifest(manifest)))
    problems.append(diff_artifact(root, REPORT_REL, render_report(report_rows)))
    problems.append(diff_artifact(root, REWRITE_REL, render_rewrite(root, literal_sites)))
    problems = [p for p in problems if p]
    if problems:
        for p in problems:
            sys.stderr.write(p + "\n")
        return 4
    sys.stdout.write(
        "check OK: %d pairs, %d non-literal sites, %d rewritable sites "
        "(deterministic); N_vaml=%d TEST_BLOCK=%d product=%d test=%d\n"
        % (len(manifest), len(report_rows), len(literal_sites),
           n_vaml, test_block, len(product), len(test))
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
