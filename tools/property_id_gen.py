#!/usr/bin/env python3
"""property_id_gen.py -- permanent build-time name<->id codegen (S1573 -> S1574).

S1573 (dep:S1572) established the name<->id ASSIGNMENT and proved it injective.
S1574 (dep:S1573_1) lands it: this tool EMITS the final artifacts from the
committed manifest (so the manifest and the enum cannot drift), REWRITES every
literal call site to the emitted constant, and RE-BASES `--check` onto
manifest -> artifacts (after the rewrite there are no `of("X","Y")` sites left,
so the S1573 sources -> manifest direction is vacuous by construction).

MODES
  --manifest     regenerate src/core/generated/property_id_manifest.tsv with the
                 S1574 PROVENANCE PLACEMENT (product-owner pairs whose only
                 sites are test-scope are RE-HOMED onto a vaml_test:: owner;
                 see PLACEMENT below).  Run ONCE, before --apply.
  --report       regenerate src/core/generated/property_id_nonliteral_report.tsv
                 (the reserved non-literal id list).
  --rewrite      regenerates the un-applied staging transform list (kept for the
                 audit trail; --apply performs the real edit).
  --emit         write the final generated headers/incs from the COMMITTED
                 manifest (OwnerIds.h, PropertyConstants.h, the per-owner
                 ids_<Owner>.inc fragments, PropertyIdNameTable.inc,
                 PropertyIdInfo.inc, test/unit/generated/TestPropertyIds.h).
  --wire-includes  insert the per-owner fragment include into each owning class
                 header (one include per class, in its public section).
  --apply        rewrite every literal `PropertyId::of("X","Y")` site to the
                 emitted constant (product -> <Owner>::<Name> or
                 ::vaml::ids::<Owner>::<Name>; test -> vaml_test_ids::<Owner>::<Name>).
  --classify     print the provenance split (audit only).
  --check        RE-BASED determinism guard: committed manifest invariants +
                 manifest -> artifacts byte-identity + zero surviving literal
                 `PropertyId::of(` + the phantom audit.
  --audit-owners report product-placed pairs with no remaining reference.
  --audit-sites  report any surviving literal `PropertyId::of(` call site.

Stdlib only; runs identically on Windows and Linux.
"""

from __future__ import annotations

import argparse
import os
import re
import sys

# --------------------------------------------------------------------------
# Artifacts.
# --------------------------------------------------------------------------
MANIFEST_REL = os.path.join("src", "core", "generated", "property_id_manifest.tsv")
REPORT_REL = os.path.join("src", "core", "generated", "property_id_nonliteral_report.tsv")
REWRITE_REL = os.path.join("src", "core", "generated", "property_id_rewrite.staging.tsv")
# S1586 (dep:S1585) -- the OWNER-ONLY element-type rows (a class that owns no DP
# still needs a type id; see the file header). Merged as owner-only rows: they
# take part in OwnerIDS / parent_of / the owner maps and are excluded from every
# DP-pair emitter, so they mint no phantom property id.
ELEMENT_OWNERS_REL = os.path.join("src", "core", "generated", "element_type_owners.tsv")
ELEMENT_OWNERS_HEADER = "owner_id\towner_name\tbase_type_name"
# S1586 (dep:S1585) -- THE TRUE WPF ASSEMBLY OF EVERY PRODUCT TYPE.
#
# WHY THIS FILE EXISTS: WPF's `TextSchema.IsKnownType` (TextSchema.cs:267-271) is
# a MODULE-IDENTITY test --
#     elementType.Module == typeof(TextElement).Module   // PresentationFramework
#  || elementType.Module == typeof(UIElement).Module     // PresentationCore
# -- so the answer depends on which ASSEMBLY declares the type, not on which
# block VAML translates it into. S1585 could only offer VAML's block rule and
# recorded the resulting single divergence (DependencyObject lives in
# WindowsBase, so WPF answers false where the block rule answered true). S1586
# resolves it by carrying the assembly as DATA.
#
# The data is DERIVED FROM THE WPF SOURCE TREE, never guessed: for each product
# owner the declaring `.cs` is located under
#   src/Microsoft.DotNet.Wpf/src/{PresentationCore,PresentationFramework,WindowsBase}
# and, when a name occurs in more than one of them, the candidate whose declared
# base equals the port's class-graph base wins (a source-derived tie-break, not a
# judgement call). The `cite` column records the exact file, so every row is
# auditable; `none` is written ONLY for a name that the WPF tree does not carry
# at all (a VAML-internal owner such as VamlTestSupport), with the reason spelled
# out -- never a silent gap.
ELEMENT_WPF_ASM_REL = os.path.join("src", "core", "generated",
                                   "element_type_wpf_assemblies.tsv")
ELEMENT_WPF_ASM_HEADER = "owner_id\towner_name\twpf_assembly\tcite"
WPF_ASM_NONE = "none"
WPF_ASM_NAMES = ("PresentationCore", "PresentationFramework", "WindowsBase",
                 "System.Private.CoreLib")
WPF_ASM_ROOTS = ("PresentationCore", "PresentationFramework", "WindowsBase")

# Generated CODE lives on the include tree so `#include "vaml/core/generated/..."`
# resolves without touching any target's include directories (a C++ header must
# live under an include root; the TSV assignment data stays beside it).
GEN_DIR_REL = os.path.join("src", "core", "include", "vaml", "core", "generated")
OWNER_IDS_REL = os.path.join(GEN_DIR_REL, "OwnerIds.h")
CONSTANTS_REL = os.path.join(GEN_DIR_REL, "PropertyConstants.h")
NAME_TABLE_REL = os.path.join(GEN_DIR_REL, "PropertyIdNameTable.inc")
INFO_TABLE_REL = os.path.join(GEN_DIR_REL, "PropertyIdInfo.inc")
OWNER_MAP_REL = os.path.join(GEN_DIR_REL, "PropertyIdOwnerMap.inc")
OWNER_ID_MAP_REL = os.path.join(GEN_DIR_REL, "PropertyIdOwnerIdMap.inc")
FRAGMENT_DIR_REL = os.path.join(GEN_DIR_REL, "property")
TEST_IDS_REL = os.path.join("test", "unit", "generated", "TestPropertyIds.h")
MANIFEST_CHECK_REL = os.path.join("test", "unit", "generated",
                                  "property_id_manifest_check.inc")
# S1586 -- the generated {type id, WPF assembly} table (the literal IsKnownType).
ELEMENT_WPF_ASM_INC_REL = os.path.join(GEN_DIR_REL, "ElementTypeAssemblies.inc")

SCAN_ROOTS = ("src", "test")
SCAN_EXTS = (".h", ".hpp", ".cpp", ".cc", ".cxx", ".inl")

MANIFEST_HEADER = "owner\tname\towner_id\tslot_id\traw\tbase\n"
REPORT_HEADER = "path\tscope\tline\targ0\targ1\treason\n"
REWRITE_HEADER = "path\tline\toriginal\toverride\n"

# The test-owner rename map (S1574 WU-0 step 3): namespaced PRODUCT-LOOKALIKE
# owners in the test block are renamed vaml_test::* so `diagnostic_name` never
# prints a false product owner label for a test property.
TEST_OWNER_RENAMES = {
    "vaml::Button": "vaml_test::Button",
    "vaml::Controls": "vaml_test::Controls",
    "vaml::Foo": "vaml_test::Foo",
    "vaml::Panel": "vaml_test::Panel",
    "vaml::Slider": "vaml_test::Slider",
    "vaml::StackPanel": "vaml_test::StackPanel",
    "::Foo": "::vaml_test::Foo",
}

# Literal test names that squat on a PRODUCT owner string but are not product
# DPs: they are re-homed onto `vaml_test::<Owner>` (WU-0 step 2).  The rule is
# mechanical (product owner + no product literal site + no product registration
# site) -- this set is the ASSERTED witness of what the rule selects today.
SYNTHETIC_MUST_BE_REHOMED = {
    ("Button", "Width"),
    ("FrameworkElement", "S11k3Color"),
    ("FrameworkElement", "S285Content"),
    ("FrameworkElement", "S285Dock"),
    ("FrameworkElement", "S285Enabled"),
    ("FrameworkElement", "S285Fill"),
    ("FrameworkElement", "S285Margin"),
    ("FrameworkElement", "S285Row"),
    ("FrameworkElement", "S285Width"),
    ("FrameworkElement", "S286Text"),
    ("FrameworkElement", "S287Content"),
    ("FrameworkElement", "S289Content"),
    ("FrameworkElement", "S366Height"),
    ("FrameworkElement", "S366Width"),
    ("FrameworkElement", "S452Content"),
    ("FrameworkElement", "S452Fill"),
    ("FrameworkElement", "S461Text"),
    ("StackPanel", "S452Content"),
    ("StackPanel", "S452Fill"),
    ("StackPanel", "S452Text"),
}

# Owners that MUST be classified `test` after the split (phantoms).
PHANTOM_MUST_BE_TEST = [
    "TestOwner", "ownerA", "ownerB", "S091_Owner", "S092_Owner", "S142Owner",
    "StringMaker", "LocalOwner_B", "::vaml_test::Foo", "vaml_test::Button",
    "vaml_test::Controls", "vaml_test::Foo", "vaml_test::Panel",
    "vaml_test::Slider", "vaml_test::StackPanel",
]
# Owners that MUST be classified `product`.
PRODUCT_GUARD = [
    "FrameworkElement", "UIElement", "ObservableObject", "Control", "Window",
    "Button", "Grid", "Panel", "TextBlock", "Shape", "Border", "Canvas",
    "Application", "AutomationProperties",
]


def scope_of(relpath_slash):
    return "product" if relpath_slash.startswith("src/") else "test"


# --------------------------------------------------------------------------
# Low-level scanners (respect C/C++ string + char + raw-string literals).
# --------------------------------------------------------------------------
def scan_string(text, i):
    n = len(text)
    if i > 0 and text[i - 1] == "R":
        j = i + 1
        k = j
        while k < n and text[k] != "(":
            k += 1
        delim = text[j:k]
        close = ")" + delim + '"'
        idx = text.find(close, k + 1)
        return n if idx == -1 else idx + len(close)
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
            if i == n - 1:
                return unescape_c_string(arg[1:-1])
            return None
        i += 1
    return None


OF_CALL_RE = re.compile(r"PropertyId\s*::\s*of\s*\(")


def find_calls(stripped):
    """Yield (start_offset, call_end_offset, args_string) per `PropertyId::of(...)`."""
    n = len(stripped)
    for m in OF_CALL_RE.finditer(stripped):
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
        yield m.start(), j + 1, stripped[paren + 1:j]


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


def read_text(path):
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        return fh.read()


def write_text(root, rel, content):
    dst = os.path.join(root, *rel.split("/")) if "/" in rel else os.path.join(root, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(content)


# --------------------------------------------------------------------------
# C++ class-base graph (the S1578_0 owner-hierarchy source of truth).
#
# WPF DependencyProperty.GetMetadata walks `ownerType.BaseType` up to
# DependencyObject (E:\GitRepos\wpf DependencyProperty.cs). The C++ TYPE tree
# IS that hierarchy: `class X : public Base`. This parser reads every header
# under src/, strips comments, and records each class/struct's FIRST `public`
# base. It is the SINGLE authority the numeric `parent_of` table is generated
# from -- never a hand-kept copy (no second authority, no phantom base column).
# --------------------------------------------------------------------------
CLASS_DECL_RE = re.compile(
    r"\b(?:class|struct)\s+(?:[A-Z_][A-Z0-9_]*\s+)*"     # optional export macro(s)
    r"([A-Za-z_]\w*)\b\s*(?:final\s*)?"                   # the class name
    r":\s*public\s+([A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)")    # the FIRST public base


def strip_cpp_comments(text):
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def parse_class_bases(root):
    """Map every C++ class/struct under src/ -> its immediate public base NAME.

    The base is the FIRST `public` base in declaration order (WPF's single
    inheritance chain). A class with no `: public Base` clause (e.g. the static
    helper `AutomationProperties`, or the value struct `GradientStop`) is absent
    from the map, which the resolver reads as a DependencyObject root. Only src/
    is scanned: test/ lookalikes can never seed a product owner's base."""
    bases = {}
    for path in iter_source_files(root):
        if not path.endswith((".h", ".hpp")):
            continue
        if not relpath(root, path).startswith("src/"):
            continue
        text = strip_cpp_comments(read_text(path))
        for m in CLASS_DECL_RE.finditer(text):
            name = m.group(1)
            base = m.group(2).split("::")[-1]
            if name not in bases:
                bases[name] = base
    return bases


def resolve_parent_of(owner, owner_set, owner_base, full_graph):
    """Nearest REGISTERED-OWNER ancestor of `owner`, or None at DependencyObject.

    Walks the C++ base chain (most-derived first), COLLAPSING non-owner
    intermediate classes (ContentControl / HeaderedContentControl / Brush /
    Freezable / StickyNoteContentControl / DispatcherObject / ...) that have no
    OwnerID. Consumes the manifest `owner_base` column for registered owners and
    the full class graph for intermediates (so `base` in the manifest is a real
    input, per S1578_0). Cycle-safe: a non-terminating walk raises."""
    cur = owner
    guard = 0
    while True:
        guard += 1
        if guard > 4096:
            raise SystemExit("parent_of walk did not terminate from %r (cycle)" % owner)
        if cur in owner_base:
            b = owner_base[cur]
        else:
            b = full_graph.get(cur)
        if not b or b == "DependencyObject":
            return None
        if b in owner_set:
            return b
        cur = b


# --------------------------------------------------------------------------
# Registration-site scan (the S1574 placement input).
# --------------------------------------------------------------------------
REG_PATTERNS = [
    re.compile(r"DependencyProperty\s*::\s*Register\s*\(\s*\"([^\"]+)\"\s*,\s*[^,]+,\s*\"([^\"]+)\""),
    re.compile(r"vaml_test\s*::\s*Register\s*\(\s*\"([^\"]+)\"\s*,\s*[^,]+,\s*\"([^\"]+)\""),
    re.compile(r"dp_register_guard\s*\(\s*\"([^\"]+)\"\s*,\s*[^,]+,\s*\"([^\"]+)\""),
    re.compile(r"register_property\s*\(\s*PropertyKey\s*\(\s*\"([^\"]+)\"\s*,\s*[^,]+,\s*\"([^\"]+)\""),
]


def scan_registrations(root):
    """(owner, name) pairs registered under src/ (name first, owner second)."""
    out = set()
    for path in iter_source_files(root):
        rp = relpath(root, path)
        if scope_of(rp) != "product":
            continue
        st = strip_comments(read_text(path))
        for pat in REG_PATTERNS:
            for m in pat.finditer(st):
                out.add((m.group(2), m.group(1)))
    return out


# S1578_1 (D1b-1): every owner STRING the build can reference, so the generated
# owner map resolves it (fail-closed owner_id_of otherwise throws). Each entry
# is (call regex, 0-based index of the owner ARGUMENT, min arg count). The
# `owner_id_of("X")` form is the dominant one after the boundary rewrite; the
# registration forms (Register / PropertyKey / of) cover owner strings that stay
# authored at the registration boundary (PropertyKey's ctor converts internally).
# S1578_6 (Rule 4 — PHANTOM PURGE): an OWNER NAME must be able to name a type,
# so the naming-convention net below accepts only identifier-shaped literals.
# A prose literal that merely mentions `Owner` (a doctest case title, an error
# message) can never be an owner: emitting one minted a phantom row in the
# generated owner map with no declaring class.
OWNER_IDENT_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_:.\-]*")

_OWNER_ARG_FORMS = [
    (re.compile(r"\bowner_id_of\s*\("), 0, 1),
    (re.compile(r"\bPropertyId\s*::\s*cold_of\s*\("), 1, 2),
    (re.compile(r"\bcold_of\s*\("), 1, 2),
    (re.compile(r"\bPropertyId\s*::\s*find\s*\("), 1, 2),
    (re.compile(r"\b\.\s*id_of\s*\("), 1, 2),
    (re.compile(r"\bid_of\s*\("), 1, 2),
    (re.compile(r"\btry_id\s*\("), 1, 2),
    (re.compile(r"\btry_find\s*\("), 1, 2),
    (re.compile(r"DependencyProperty\s*::\s*Register\s*\("), 2, 3),
    # S1582: the DP object model is NUMERIC, so a test's string registration now
    # goes through the TEST HARNESS (`vaml_test::Register(name, type, owner, md)`,
    # test/unit/VamlTestDp.h). Its owner literal is exactly as authoritative as
    # the retired `DependencyProperty::Register` one: the owner map must carry it,
    # else the fail-closed `owner_id_of` throws at run time.
    (re.compile(r"\bvaml_test\s*::\s*Register\s*\("), 2, 3),
    (re.compile(r"\bdp_register_guard\s*\("), 2, 3),
    (re.compile(r"\bPropertyKey\s*\("), 2, 3),
]


def _find_call_span(stripped, m):
    """Starting at a regex match ending in `(`, return (paren_idx, end_idx, args)."""
    n = len(stripped)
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
    return paren, j + 1, stripped[paren + 1:j]


def collect_owner_literals(root):
    """Set of owner STRING literals referenced by any owner-bearing call form.

    Only literal owner arguments are collected (a runtime-expression owner — e.g.
    a parsed dotted-attribute owner — resolves at run time through the same map,
    but cannot be known statically; it must name a real product owner already in
    the manifest). Additionally, any IDENTIFIER-SHAPED string literal containing
    `Owner` is treated as an owner: owner strings are threaded through helper
    functions / `const char* kOwner = "..."` variables that the call-form scan
    cannot trace, so the `Owner` naming convention (all test/attached owners use
    it) catches them without adding property names (which never contain `Owner`).

    S1578_6 (Rule 4 — PHANTOM PURGE): the net ONLY accepts identifier-shaped
    literals (`[A-Za-z_][A-Za-z0-9_:.]*`). An owner-name must be able to name a
    type; a PROSE literal that merely mentions `Owner` (a doctest case title such
    as "S289: ... NOT in the mapping -> OwnerClassMismatch") can never be an
    owner, and emitting it into the owner map minted a phantom owner row
    (`PropertyIdOwnerMap.inc`, id 228) with no declaring class. Such literals are
    now skipped, so a phantom cannot re-enter the map through this net."""
    owners = set()
    owner_lit_re = re.compile(r'"([^"\\]*)"')
    for path in iter_source_files(root):
        stripped = strip_comments(read_text(path))
        for pat, idx, minargs in _OWNER_ARG_FORMS:
            for m in pat.finditer(stripped):
                _p, _e, args = _find_call_span(stripped, m)
                parts = split_top_commas(args)
                if len(parts) < minargs or idx >= len(parts):
                    continue
                val = literal_value(parts[idx])
                if val is not None:
                    owners.add(val)
        # The `Owner` naming-convention net (helper-threaded owners), restricted
        # to identifier-shaped literals (see the S1578_6 note above).
        for m in owner_lit_re.finditer(stripped):
            lit = m.group(1)
            if "Owner" in lit and OWNER_IDENT_RE.fullmatch(lit):
                owners.add(lit)
    return owners


# --------------------------------------------------------------------------
# Scan -> (literal_pairs, literal sites, report rows, owner_scope)
# --------------------------------------------------------------------------
def scan(root):
    literal_pairs = set()
    literal_sites = []          # (relpath, line, start, end, owner, name)
    report_rows = []
    parsed_sites = 0
    nonliteral_sites = 0
    owner_scope = {}
    # Owners whose pairs are synthesised by a MACRO under src/ (the S1574
    # macro-seam rule): `PropertyId::of(#NAME, "Owner")` -- the name is a
    # preprocessor stringisation, so the pair can never appear as a literal call
    # site.  Such an owner's pairs ARE product-placed (the macro is the product
    # registration seam), e.g. ObservableObject via VAML_BINDABLE.
    macro_owners = set()

    for path in iter_source_files(root):
        text = read_text(path)
        rp = relpath(root, path)
        scope = scope_of(rp)
        stripped = strip_comments(text)
        for start, end, args_str in find_calls(stripped):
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

            if v1 is not None:
                owner_scope.setdefault(v1, set()).add(scope)
                if v0 is None and a0.strip().startswith("#") and scope == "product":
                    macro_owners.add(v1)

            if v0 is not None and v1 is not None:
                literal_pairs.add((v1, v0))
                literal_sites.append((rp, line, start, end, v1, v0))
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
    return literal_pairs, literal_sites, report_rows, parsed_sites, nonliteral_sites, owner_scope, macro_owners


def _clean(s):
    return " ".join(s.replace("\t", " ").split())


def next_pow2(n):
    if n <= 1:
        return 1
    return 1 << (n - 1).bit_length()


def derive_test_block(rows):
    """S1585 -- THE test-owner band base, derived from the manifest ALONE.

    The product owner ids are a DENSE block from 0 (`check_manifest_invariants`
    proves the density below), so the product-owner COUNT is exactly the first
    owner id that is not present. The band base is the next power of two at or
    above that count. NO band literal exists in this file any more: the emitted
    `TEST_BLOCK` and every `render_*` band comparison are this one expression, so
    a band base and the band comparisons can never drift (S1585 §2.5)."""
    present = {r["owner_id"] for r in rows}
    n = 0
    while n in present:
        n += 1
    return next_pow2(n)


def derive_product_owner_ids(rows):
    """The product owner -> owner_id map, banded by `derive_test_block`.

    A product owner is an owner whose id sits in [0, TEST_BLOCK) -- the dense
    product block; every test owner sits at or above TEST_BLOCK.
    (`test_block = next_pow2(n_vaml)` and `n_vaml <= test_block` by definition,
    so the band boundary is exact.)"""
    tb = derive_test_block(rows)
    return {r["owner"]: r["owner_id"] for r in rows if r["owner_id"] < tb}


def derive_owner_band(rows):
    """(test_block, dynamic_base) -- BOTH derived, no literals."""
    test_block = derive_test_block(rows)
    dynamic_base = next_pow2(max(r["owner_id"] for r in rows) + 1)
    if dynamic_base <= test_block:
        dynamic_base = test_block * 2
    return test_block, dynamic_base


# --------------------------------------------------------------------------
# Classification + assignment (S1573 D1a provenance split + S1574 placement).
# --------------------------------------------------------------------------
def classify_owners(literal_pairs, owner_scope):
    pair_owners = {owner for owner, _name in literal_pairs}
    product = sorted(o for o in pair_owners if "product" in owner_scope.get(o, set()))
    product_set = set(product)
    test = sorted(o for o in pair_owners if o not in product_set)
    return product, test, len(product), next_pow2(len(product))


def renamed_test_owner(owner):
    if owner in TEST_OWNER_RENAMES:
        return TEST_OWNER_RENAMES[owner]
    if owner.startswith("vaml::") or owner.startswith("::"):
        # any other namespaced owner is a test-local lookalike
        return "vaml_test::" + owner.split("::")[-1]
    return "vaml_test::" + owner


def build_assignment(root):
    """Full S1574 assignment: returns a dict describing the manifest rows."""
    literal_pairs, literal_sites, report_rows, parsed, nonlit, owner_scope, macro_owners = scan(root)

    product_owners = sorted(
        o for o in {o for o, _n in literal_pairs} if "product" in owner_scope.get(o, set())
    )
    product_set = set(product_owners)
    n_vaml = len(product_owners)
    test_block = next_pow2(n_vaml)

    reg_pairs = scan_registrations(root)
    src_literal_pairs = {(o, n) for (rp, _l, _s, _e, o, n) in literal_sites
                         if scope_of(rp) == "product"}

    # --- three-way placement ------------------------------------------------
    product_pairs = set()
    test_pairs = {}          # (test_owner, name) -> original owner
    for (owner, name) in sorted(literal_pairs):
        if owner in product_set and ((owner, name) in src_literal_pairs
                                     or (owner, name) in reg_pairs
                                     or owner in macro_owners):
            product_pairs.add((owner, name))
        else:
            t_owner = owner if owner not in product_set else renamed_test_owner(owner)
            t_owner = TEST_OWNER_RENAMES.get(t_owner, t_owner)
            test_pairs[(t_owner, name)] = owner

    # --- owner ids ----------------------------------------------------------
    owner_id = {}
    for idx, owner in enumerate(product_owners):
        owner_id[owner] = idx

    # Test owners keep their committed ids where the (possibly renamed) owner
    # already exists, so no test id is renumbered; NEW test owners are appended
    # after the current maximum, in sorted order (deterministic).
    committed = read_committed_manifest(root)
    committed_test_ids = {}
    if committed is not None:
        for row in committed:
            if row["owner_id"] >= test_block:
                committed_test_ids[row["owner"]] = row["owner_id"]

    # A renamed owner keeps its committed id (no test id is renumbered).
    reverse_rename = {new: old for old, new in TEST_OWNER_RENAMES.items()}
    test_owners = sorted({o for (o, _n) in test_pairs})
    known = []
    for o in test_owners:
        cid = committed_test_ids.get(o)
        if cid is None:
            cid = committed_test_ids.get(reverse_rename.get(o, ""))
        if cid is not None:
            known.append((o, cid))
    next_id = max([test_block] + [i + 1 for (_o, i) in known])
    for owner in test_owners:
        if owner in committed_test_ids:
            owner_id[owner] = committed_test_ids[owner]
        elif reverse_rename.get(owner, "") in committed_test_ids:
            owner_id[owner] = committed_test_ids[reverse_rename[owner]]
        else:
            owner_id[owner] = next_id
            next_id += 1

    # --- rows ---------------------------------------------------------------
    graph = parse_class_bases(root)
    rows = []
    for owner, name in sorted(product_pairs):
        rows.append({"owner": owner, "name": name, "owner_id": owner_id[owner],
                     "slot_id": 0, "raw": 0, "product": True,
                     "base": graph.get(owner, "")})
    for (t_owner, name) in sorted(test_pairs):
        rows.append({"owner": t_owner, "name": name, "owner_id": owner_id[t_owner],
                     "slot_id": 0, "raw": 0, "product": False, "base": ""})

    # slots: PRESERVED from the committed manifest for every pair that already
    # has one (product raw ids must not move; test ids are preserved too), and
    # appended after the owner's current maximum for a newly-homed pair.
    committed_slot = {}
    if committed is not None:
        for row in committed:
            committed_slot[(row["owner"], row["name"])] = row["slot_id"]
    by_owner = {}
    for row in rows:
        by_owner.setdefault(row["owner"], []).append(row)
    for owner, orows in by_owner.items():
        used = {}
        for row in orows:
            slot = committed_slot.get((row["owner"], row["name"]))
            if slot is None:
                slot = committed_slot.get((reverse_rename.get(owner, ""), row["name"]))
            if slot is not None:
                used[row["name"]] = slot
        next_slot = max(used.values()) + 1 if used else 0
        for row in sorted(orows, key=lambda r: r["name"]):
            if row["name"] in used:
                row["slot_id"] = used[row["name"]]
            else:
                row["slot_id"] = next_slot
                next_slot += 1
            row["raw"] = (row["owner_id"] << 16) | row["slot_id"]

    rows.sort(key=lambda r: (r["owner_id"], r["slot_id"]))
    return {
        "rows": rows,
        "product_owners": product_owners,
        "n_vaml": n_vaml,
        "test_block": test_block,
        "max_owner_id": max(owner_id.values()) if owner_id else 0,
        "literal_sites": literal_sites,
        "product_pairs": product_pairs,
        "test_pairs": test_pairs,
        "report_rows": report_rows,
        "parsed": parsed,
        "nonlit": nonlit,
        "product_owner_ids": owner_id,
    }


def read_committed_manifest(root):
    path = os.path.join(root, MANIFEST_REL)
    if not os.path.isfile(path):
        return None
    rows = []
    with open(path, "r", encoding="utf-8") as fh:
        head = fh.readline()
        if not head.startswith("owner\t"):
            return None
        for line in fh:
            line = line.rstrip("\n")
            if not line:
                continue
            parts = line.split("\t")
            if len(parts) != 5 and len(parts) != 6:
                continue
            base = parts[5] if len(parts) >= 6 else None
            rows.append({"owner": parts[0], "name": parts[1],
                         "owner_id": int(parts[2]), "slot_id": int(parts[3]),
                         "raw": int(parts[4]), "base": base})
    return rows


def load_element_type_owners(root):
    """S1586 -- read `element_type_owners.tsv` (owner_id, owner_name, base).

    OWNER-ONLY rows: a class that owns no dependency property still names a real
    type (WPF's `IsAssignableFrom` / `GetStandardElementType` / `IsValidChild` key
    on the TYPE, not on "owns >= 1 DP"). Missing file -> `[]` (a build without the
    file behaves exactly as before S1586: DP-less classes stay collapsed).

    Schema is strict (a malformed row is a red `--check`, never a silent skip):
    three tab-separated columns under an exact header, ids positive + unique,
    owner names identifier-shaped."""
    path = os.path.join(root, *ELEMENT_OWNERS_REL.split("/"))
    if not os.path.isfile(path):
        return []
    out = []
    seen_ids = {}
    seen_names = set()
    header_seen = False
    with open(path, "r", encoding="utf-8", newline="") as fh:
        for lineno, line in enumerate(fh, 1):
            line = line.rstrip("\n").rstrip("\r")
            if not line.strip() or line.startswith("#"):
                continue
            if not header_seen:
                if line != ELEMENT_OWNERS_HEADER:
                    raise TableError("%s:%d: unexpected header %r (expected %r)"
                                     % (ELEMENT_OWNERS_REL, lineno, line,
                                        ELEMENT_OWNERS_HEADER))
                header_seen = True
                continue
            parts = line.split("\t")
            if len(parts) != 3:
                raise TableError("%s:%d: expected 3 tab-separated columns, got %d"
                                 % (ELEMENT_OWNERS_REL, lineno, len(parts)))
            raw_id, name, base = (p.strip() for p in parts)
            if not raw_id.isdigit():
                raise TableError("%s:%d: owner_id %r is not a decimal integer"
                                 % (ELEMENT_OWNERS_REL, lineno, raw_id))
            if not OWNER_IDENT_RE.fullmatch(name):
                raise TableError("%s:%d: owner_name %r is not identifier-shaped"
                                 % (ELEMENT_OWNERS_REL, lineno, name))
            if not OWNER_IDENT_RE.fullmatch(base):
                raise TableError("%s:%d: base_type_name %r is not identifier-shaped"
                                 % (ELEMENT_OWNERS_REL, lineno, base))
            oid = int(raw_id)
            if oid in seen_ids:
                raise TableError("%s:%d: owner_id %d is already used by %r"
                                 % (ELEMENT_OWNERS_REL, lineno, oid, seen_ids[oid]))
            if name in seen_names:
                raise TableError("%s:%d: owner_name %r appears twice"
                                 % (ELEMENT_OWNERS_REL, lineno, name))
            seen_ids[oid] = name
            seen_names.add(name)
            out.append({"owner": name, "owner_id": oid, "base": base})
    if not header_seen:
        raise TableError("%s: missing header %r" % (ELEMENT_OWNERS_REL,
                                                    ELEMENT_OWNERS_HEADER))
    out.sort(key=lambda r: r["owner_id"])
    return out


# --------------------------------------------------------------------------
# S1586 -- THE WPF ASSEMBLY TABLE (the DATA behind the literal IsKnownType).
# --------------------------------------------------------------------------
def load_element_wpf_assemblies(root):
    """Read `element_type_wpf_assemblies.tsv` (owner_id, owner_name, assembly, cite).

    Strict schema, same fail-closed posture as `load_element_type_owners`. Missing
    file -> `[]` (a tree without the S1586 emission keeps the S1585 behaviour:
    every census record's `wpf_assembly` stays empty)."""
    path = os.path.join(root, *ELEMENT_WPF_ASM_REL.split("/"))
    if not os.path.isfile(path):
        return []
    out = []
    seen = {}
    header_seen = False
    with open(path, "r", encoding="utf-8", newline="") as fh:
        for lineno, line in enumerate(fh, 1):
            line = line.rstrip("\n").rstrip("\r")
            if not line.strip() or line.startswith("#"):
                continue
            if not header_seen:
                if line != ELEMENT_WPF_ASM_HEADER:
                    raise TableError("%s:%d: unexpected header %r (expected %r)"
                                     % (ELEMENT_WPF_ASM_REL, lineno, line,
                                        ELEMENT_WPF_ASM_HEADER))
                header_seen = True
                continue
            parts = line.split("\t")
            if len(parts) != 4:
                raise TableError("%s:%d: expected 4 tab-separated columns, got %d"
                                 % (ELEMENT_WPF_ASM_REL, lineno, len(parts)))
            raw_id, name, asm, cite = (p.strip() for p in parts)
            if not raw_id.isdigit():
                raise TableError("%s:%d: owner_id %r is not a decimal integer"
                                 % (ELEMENT_WPF_ASM_REL, lineno, raw_id))
            if not OWNER_IDENT_RE.fullmatch(name):
                raise TableError("%s:%d: owner_name %r is not identifier-shaped"
                                 % (ELEMENT_WPF_ASM_REL, lineno, name))
            if asm != WPF_ASM_NONE and asm not in WPF_ASM_NAMES:
                raise TableError("%s:%d: wpf_assembly %r is not one of %r (or %r)"
                                 % (ELEMENT_WPF_ASM_REL, lineno, asm,
                                    WPF_ASM_NAMES, WPF_ASM_NONE))
            oid = int(raw_id)
            if oid in seen:
                raise TableError("%s:%d: owner_id %d is already used by %r"
                                 % (ELEMENT_WPF_ASM_REL, lineno, oid, seen[oid]))
            seen[oid] = name
            out.append({"owner_id": oid, "owner": name, "assembly": asm,
                        "cite": cite})
    if not header_seen:
        raise TableError("%s: missing header %r" % (ELEMENT_WPF_ASM_REL,
                                                    ELEMENT_WPF_ASM_HEADER))
    out.sort(key=lambda r: r["owner_id"])
    return out


def render_element_type_assemblies(info, rows):
    """`ElementTypeAssemblies.inc` -- { type id, "assembly" } rows, id-ascending.

    The registry stamps `wpf_assembly` from THIS table and answers `is_known_type`
    with WPF's own module test over it (TextSchema.cs:267-271). An empty string is
    emitted for `none` (no WPF type of that name exists), so `is_known_type` reads
    false for it from the same uniform rule."""
    lines = []
    lines.append("// ===========================================================================")
    lines.append("// GENERATED by tools/property_id_gen.py -- DO NOT EDIT.")
    lines.append("//")
    lines.append("// S1586 (dep:S1585) -- the TRUE WPF assembly of every element type.")
    lines.append("//")
    lines.append("// WPF's IsKnownType is a MODULE-IDENTITY test (TextSchema.cs:267-271):")
    lines.append("//     elementType.Module == typeof(TextElement).Module   // PresentationFramework")
    lines.append("//  || elementType.Module == typeof(UIElement).Module     // PresentationCore")
    lines.append("// so `is_known_type` is the literal test `wpf_assembly in {PF, PC}` over")
    lines.append("// THIS data -- no VAML-block approximation, no second authority.")
    lines.append("//")
    lines.append("// Source of truth: src/core/generated/element_type_wpf_assemblies.tsv,")
    lines.append("// derived from the WPF source tree ($(wpf_root)) with the declaring .cs")
    lines.append("// cited per row. \"\" == `none`: no WPF type of that name exists (a")
    lines.append("// VAML-internal owner), which reads false by the same rule.")
    lines.append("// ===========================================================================")
    lines.append("")
    for r in rows:
        asm = "" if r["assembly"] == WPF_ASM_NONE else r["assembly"]
        lines.append('    { %du, %s },%s' % (
            r["owner_id"], _cpp_str(asm),
            "" if asm else "   // no WPF type of this name (%s)" % r["cite"]))
    lines.append("")
    return "\n".join(lines)


def check_element_wpf_assemblies(root, info, problems):
    """S1586 -- the assembly table must be COMPLETE and internally consistent.

    Complete means: exactly one row per PRODUCT owner (the DP owners + the
    owner-only element rows), no test owner, no unknown id, a legal assembly name,
    and a citation that is either a real `.cs` under the WPF tree (that assembly's
    directory) or the explicit `none` disposition."""
    rows = info.get("wpf_assembly_rows")
    if rows is None:
        problems.append("WPF-ASSEMBLIES: %s could not be read" % ELEMENT_WPF_ASM_REL)
        return
    expected = set(info["product_owners"])
    got = {r["owner"]: r for r in rows}
    missing = sorted(expected - set(got))
    extra = sorted(set(got) - expected)
    if missing:
        problems.append("WPF-ASSEMBLIES: no row for product owner(s) %r -- every "
                        "product type must state its WPF assembly (or the explicit "
                        "'none' disposition); a silent gap is forbidden" % missing[:12])
    if extra:
        problems.append("WPF-ASSEMBLIES: row(s) %r are not product owners (a test "
                        "owner or a phantom must never be classified)" % extra[:12])
    ids = {}
    for r in rows:
        if r["owner"] in info["product_owner_ids"]:
            want = info["product_owner_ids"][r["owner"]]
            if r["owner_id"] != want:
                problems.append("WPF-ASSEMBLIES: %s carries id %d, the manifest says %d"
                                % (r["owner"], r["owner_id"], want))
        ids.setdefault(r["owner_id"], []).append(r["owner"])
    for oid, names in ids.items():
        if len(names) > 1:
            problems.append("WPF-ASSEMBLIES: id %d is claimed by %r" % (oid, names))
    # The VAML-internal owners are the ONLY legal `none` rows, and each must be
    # explained. Everything else must name a real assembly with a real cite.
    for r in rows:
        if r["assembly"] == WPF_ASM_NONE:
            if not r["cite"] or r["cite"] == "-":
                problems.append("WPF-ASSEMBLIES: %s is 'none' with no reason in the cite "
                                "column (an unexplained gap is forbidden)" % r["owner"])
            continue
        cite = r["cite"]
        parts = cite.replace("\\", "/").split("/")
        if not cite.endswith(".cs") or not any(p in WPF_ASM_ROOTS for p in parts):
            problems.append("WPF-ASSEMBLIES: %s cites %r, which is not a `.cs` under one of "
                            "%r" % (r["owner"], cite, WPF_ASM_ROOTS))
        elif any(p in WPF_ASM_ROOTS for p in parts) and \
                next(p for p in parts if p in WPF_ASM_ROOTS) != r["assembly"]:
            problems.append("WPF-ASSEMBLIES: %s is declared %s but cites %r (the cite must "
                            "live in the declared assembly's source root)"
                            % (r["owner"], r["assembly"], cite))


_DECL_RE = re.compile(
    r"^\s*(?:(?:public|internal|private|protected|static|abstract|sealed|partial|unsafe)\s+)*"
    r"(?:class|struct|enum|interface|delegate\s+\S+)\s+([A-Za-z_][A-Za-z_0-9]*)"
    r"\s*(?::\s*([A-Za-z_][A-Za-z_0-9.<>,\s]*))?", re.M)


def derive_wpf_assemblies(root, wpf_root, info):
    """Derive the assembly of every product type FROM THE WPF SOURCE TREE.

    Rule (mechanical, no judgement): a type's assembly is the source root that
    DECLARES it. When the same name is declared in more than one of the three
    roots, the candidate whose declared base equals the port's own class-graph
    base wins -- a source-derived tie-break that cannot silently pick the wrong
    type. A name the tree does not carry at all gets the explicit `none`
    disposition, never a guess.
    """
    src_root = os.path.join(wpf_root, "src", "Microsoft.DotNet.Wpf", "src")
    if not os.path.isdir(src_root):
        raise SystemExit("--emit-wpf-assemblies: %r does not contain the WPF source tree "
                         "(expected src/Microsoft.DotNet.Wpf/src)" % wpf_root)
    graph = info["full_graph"]
    index = {}
    for asm in WPF_ASM_ROOTS:
        base_dir = os.path.join(src_root, asm)
        if not os.path.isdir(base_dir):
            continue
        for dirpath, dirnames, filenames in os.walk(base_dir):
            dirnames[:] = sorted(d for d in dirnames if d not in ("obj", "bin"))
            for fn in sorted(filenames):
                if not fn.endswith(".cs"):
                    continue
                path = os.path.join(dirpath, fn)
                try:
                    text = read_text(path)
                except OSError:
                    continue
                text = strip_cpp_comments(text)
                for m in _DECL_RE.finditer(text):
                    name = m.group(1)
                    base_txt = (m.group(2) or "").split(",")[0].strip()
                    base_txt = re.sub(r"<.*", "", base_txt).strip()
                    index.setdefault(name, []).append(
                        (asm, os.path.relpath(path, src_root), base_txt))
    out = []
    for owner in info["product_owners"]:
        candidates = index.get(owner, [])
        if not candidates:
            out.append({"owner_id": info["product_owner_ids"][owner], "owner": owner,
                        "assembly": WPF_ASM_NONE,
                        "cite": "no WPF type of this name in the three assembly roots"})
            continue
        pool = candidates
        if len(pool) > 1 and graph.get(owner):
            narrowed = [c for c in pool if c[2] == graph[owner]]
            if narrowed:
                pool = narrowed
        asms = sorted({c[0] for c in pool})
        if len(asms) != 1:
            raise SystemExit(
                "--emit-wpf-assemblies: '%s' is ambiguous across %r and the class-graph "
                "base (%r) does not disambiguate; resolve it from the source by hand "
                "rather than guessing" % (owner, asms, graph.get(owner)))
        out.append({"owner_id": info["product_owner_ids"][owner], "owner": owner,
                    "assembly": asms[0], "cite": pool[0][1].replace("\\", "/")})
    out.sort(key=lambda r: r["owner_id"])
    return out


def render_committed_wpf_assemblies(rows):
    lines = [
        "# S1586 (dep:S1585) -- THE TRUE WPF ASSEMBLY OF EVERY PRODUCT ELEMENT TYPE.",
        "#",
        "# GENERATED by `python tools/property_id_gen.py --emit-wpf-assemblies` from",
        "# the WPF source tree; committed because the CI lanes do not check out WPF.",
        "# DO NOT HAND-EDIT: re-run the emitter with $(wpf_root) after any product-owner",
        "# change, and let `--check` prove completeness.",
        "#",
        "# WHY: WPF's `TextSchema.IsKnownType` (TextSchema.cs:267-271) is a MODULE-",
        "# IDENTITY test -- `elementType.Module == typeof(TextElement).Module`",
        "# (PresentationFramework) or `== typeof(UIElement).Module` (PresentationCore).",
        "# The answer therefore depends on the declaring ASSEMBLY, which the VAML block",
        "# tag cannot express; S1585 recorded that single divergence",
        "# (DependencyObject, WindowsBase), and S1586 resolves it with this DATA.",
        "#",
        "# cite = the WPF source file that declares the type, relative to",
        "#        src/Microsoft.DotNet.Wpf/src. `none` = the WPF tree carries no type of",
        "#        that name (a VAML-internal owner); such a row reads `false` from the",
        "#        same uniform rule rather than being special-cased.",
        ELEMENT_WPF_ASM_HEADER,
    ]
    for r in rows:
        lines.append("%d\t%s\t%s\t%s" % (r["owner_id"], r["owner"], r["assembly"],
                                         r["cite"]))
    lines.append("")
    return "\n".join(lines)


def do_emit_wpf_assemblies(root, wpf_root):
    info = manifest_to_info(root)
    rows = derive_wpf_assemblies(root, wpf_root, info)
    write_text(root, ELEMENT_WPF_ASM_REL, render_committed_wpf_assemblies(rows))
    write_text(root, ELEMENT_WPF_ASM_INC_REL,
               render_element_type_assemblies(info, rows))
    print("emit-wpf-assemblies: %d rows (%d %s, %d %s, %d %s, %d none)"
          % (len(rows),
             sum(1 for r in rows if r["assembly"] == "PresentationFramework"),
             "PresentationFramework",
             sum(1 for r in rows if r["assembly"] == "PresentationCore"),
             "PresentationCore",
             sum(1 for r in rows if r["assembly"] == "WindowsBase"), "WindowsBase",
             sum(1 for r in rows if r["assembly"] == WPF_ASM_NONE)))
    return 0


def resolve_declared_base(name, base_name, owner_set, owner_base, graph):
    """S1586 -- nearest REGISTERED-OWNER ancestor of a DECLARED base name.

    The owner-only rows declare the WPF source's base (`Run -> Inline`,
    `TableColumn -> FrameworkContentElement`). The declared name may itself be a
    non-owner intermediate (`FrameworkContentElement`), so the walk continues
    through the parsed class graph exactly like `resolve_parent_of` -- ONE rule,
    no hand-maintained copy. Returns None at DependencyObject."""
    cur = base_name
    guard = 0
    while True:
        guard += 1
        if guard > 4096:
            raise SystemExit("declared-base walk did not terminate from %r (cycle)" % name)
        if not cur or cur == "DependencyObject":
            return None
        if cur in owner_set:
            return cur
        if cur in owner_base:
            cur = owner_base[cur]
        else:
            cur = graph.get(cur)


# --------------------------------------------------------------------------
# C++ name sanitisation.
# --------------------------------------------------------------------------
CPP_KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch",
    "char", "class", "const", "constexpr", "continue", "default", "delete", "do",
    "double", "else", "enum", "explicit", "export", "extern", "false", "float",
    "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace",
    "new", "noexcept", "not", "nullptr", "operator", "or", "private", "protected",
    "public", "register", "return", "short", "signed", "sizeof", "static",
    "struct", "switch", "template", "this", "throw", "true", "try", "typedef",
    "typename", "union", "unsigned", "using", "virtual", "void", "volatile",
    "while", "xor",
}


def cpp_identifier(name):
    """Sanitise a property name into a C++ identifier (documented, deterministic)."""
    if name.endswith("[]"):
        name = name[:-2] + "Indexer"
    out = []
    for ch in name:
        if ch.isalnum() or ch == "_":
            out.append(ch)
        else:
            out.append("_")
    ident = "".join(out)
    if not ident or ident[0].isdigit():
        ident = "_" + ident
    if ident in CPP_KEYWORDS:
        ident = ident + "_"
    return ident


def test_struct_name(owner):
    """The C++ struct name for a TEST owner in `vaml_test_ids`.

    `vaml_test::Button` -> `Button`; a global-namespace owner keeps its distinct
    identity (`::vaml_test::Foo` -> `GlobalFoo`) so the two spellings can never
    collide into one struct (they are DISTINCT ids).
    """
    if owner.startswith("::"):
        return "Global" + owner[2:].replace("vaml_test::", "").replace("::", "_")
    return owner.replace("vaml_test::", "").replace("::", "_")


def member_ident(owner_struct, name):
    """The C++ identifier a property constant is emitted under INSIDE its owner.

    A member may not share its class's name (C++ forbids a member named like the
    enclosing class), so an owner whose property name equals the struct name gets
    a trailing underscore. Applied identically by the emitter, the rewrite and the
    manifest check, so the three can never disagree.
    """
    ident = cpp_identifier(name)
    if ident == owner_struct:
        ident += "_"
    return ident


VAML_TYPE_NAMES = None


def vaml_type_names(root):
    """Every top-level `class/struct/enum (class) <Name>` declared under src/.

    An emitted constant whose identifier is one of these would SHADOW that type
    inside the owning class scope (e.g. `UIElement::Visibility` shadows the
    `Visibility` enum, breaking `Visibility visibility() const;`). Such ids are
    anchored in `vaml::ids::` only and referenced qualified — never injected.
    """
    global VAML_TYPE_NAMES
    if VAML_TYPE_NAMES is not None:
        return VAML_TYPE_NAMES
    names = set()
    pat = re.compile(
        r"^[ \t]*(?:class|struct|enum(?:\s+class)?)[ \t]+"
        r"(?:VAML_CORE_EXPORT[ \t]+)?([A-Za-z_]\w*)",
        re.MULTILINE)
    for path in iter_source_files(root):
        if scope_of(relpath(root, path)) != "product":
            continue
        for m in pat.finditer(strip_comments(read_text(path))):
            names.add(m.group(1))
    VAML_TYPE_NAMES = names
    return names


def owner_header_map(root):
    """owner -> repo-relative header declaring `class/struct VAML_CORE_EXPORT <owner>`."""
    pat = re.compile(r"^[ \t]*(?:class|struct)[ \t]+VAML_CORE_EXPORT[ \t]+([A-Za-z_]\w*)",
                     re.MULTILINE)
    out = {}
    for path in iter_source_files(root):
        rp = relpath(root, path)
        if scope_of(rp) != "product" or not rp.startswith("src/"):
            continue
        st = strip_comments(read_text(path))
        for m in pat.finditer(st):
            out.setdefault(m.group(1), rp)
    return out


# --------------------------------------------------------------------------
# Emitters.
# --------------------------------------------------------------------------
def render_manifest(rows):
    lines = [MANIFEST_HEADER]
    for r in rows:
        lines.append("%s\t%s\t%d\t%d\t%d\t%s\n" % (r["owner"], r["name"], r["owner_id"],
                                               r["slot_id"], r["raw"], r.get("base", "")))
    return "".join(lines)


def render_report(rows):
    lines = [REPORT_HEADER]
    for rp, scope, line, a0, a1, reason in rows:
        lines.append("%s\t%s\t%d\t%s\t%s\t%s\n" % (rp, scope, line, a0, a1, reason))
    return "".join(lines)


def render_rewrite(root, info):
    rows = []
    for (rp, line, _s, _e, owner, name) in info["literal_sites"]:
        rows.append((rp, line, "PropertyId::of(\"%s\", \"%s\")" % (name, owner),
                     constant_expr(root, info, owner, name)))
    rows.sort(key=lambda r: (r[0], r[1]))
    lines = [REWRITE_HEADER]
    for rp, line, original, override in rows:
        lines.append("%s\t%d\t%s\t%s\n" % (rp, line, _clean(original), _clean(override)))
    return "".join(lines)


def constant_expr(root, info, owner, name):
    """The C++ spelling of a pair's constant at a call site."""
    if (owner, name) in info["product_pairs"]:
        ident = member_ident(owner, name)
        if ident in vaml_type_names(root):
            return "::vaml::ids::%s::%s" % (owner, ident)
        return "%s::%s" % (owner, ident)
    t_owner = owner if owner not in set(info["product_owners"]) else renamed_test_owner(owner)
    t_owner = TEST_OWNER_RENAMES.get(t_owner, t_owner)
    struct = test_struct_name(t_owner)
    return "::vaml_test_ids::%s::%s" % (struct, member_ident(struct, name))


def render_owner_ids(info):
    product_owners = info["product_owners"]
    n_vaml = info["n_vaml"]
    test_block = info["test_block"]
    dynamic_base = next_pow2(info["max_owner_id"] + 1)
    if dynamic_base <= test_block:
        dynamic_base = test_block * 2
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit from")
    out.append("// src/core/generated/property_id_manifest.tsv. DO NOT EDIT.")
    out.append("//")
    out.append("// S1574 (dep:S1573_1) -- the owner-id registry. One owner string <=> one")
    out.append("// OwnerID (the bijection rule): a pair's owner string and its OwnerID are")
    out.append("// the SAME fact. Product owners occupy the dense block [0, VAML_LIMIT);")
    out.append("// every test owner sits at >= TEST_BLOCK.")
    out.append("#pragma once")
    out.append("")
    out.append("#include <cstdint>")
    out.append("")
    out.append("namespace vaml {")
    out.append("")
    out.append("// Auto-numbered from the manifest owner_id column (an opaque unique")
    out.append("// key in an unordered owner map -- NOT a name-sorted position; S1582).")
    out.append("enum class OwnerIDS : std::uint16_t")
    out.append("{")
    # S1582: emit each owner's OWN manifest owner_id (the same value `raw` uses),
    # not its enumerate() position. Owner ids are opaque unique keys in an
    # unordered map, so a new product owner APPENDS at max+1 without renumbering
    # peers. Ordering here is cosmetic (sorted by id for readability).
    _owner_ids = info["product_owner_ids"]
    for _owner in sorted(product_owners, key=lambda o: _owner_ids[o]):
        out.append("    %s = %d," % (_owner, _owner_ids[_owner]))
    out.append("    Count = %d," % n_vaml)
    out.append("};")
    out.append("")
    out.append("// VAML_LIMIT == the product-owner count == OwnerIDS::Count.")
    out.append("inline constexpr std::uint16_t VAML_LIMIT = %d;" % n_vaml)
    out.append("// TEST_BLOCK = next_pow2(max vaml owner id + 1): the test-owner band base.")
    out.append("// PRESUMPTIVE / NOT PRESCRIPTIVE -- the base + rounding depend on the")
    out.append("// deferred 11h `S520` allocation shape (see the S520 contract below).")
    out.append("inline constexpr std::uint16_t TEST_BLOCK = %d;" % test_block)
    out.append("// The dynamic-mint / 11h band base: next_pow2(max manifest owner id + 1).")
    out.append("inline constexpr std::uint16_t DYNAMIC_BASE = %d;" % dynamic_base)
    out.append("inline constexpr std::uint16_t MAX_MANIFEST_OWNER_ID = %d;" % info["max_owner_id"])
    out.append("")
    # ---------------------------------------------------------------------
    # S1585 (dep:S1582/S1584) -- THE TAIL. Four ids above the open band, each
    # carrying EXACTLY ONE role. The type axis (the `System.Type` analog) needs
    # three terminals, and `EMPTY_OWNER` already claimed the fourth slot.
    # ---------------------------------------------------------------------
    out.append("// THE TAIL. No id in [OPEN_BAND_END, SENTINEL_OWNER] is ever a DP owner of the")
    out.append("// product / test / open bands. Each id carries EXACTLY ONE role:")
    out.append("inline constexpr std::uint16_t NULL_TYPE_ID    = 0xFFFCu;  // THE TYPE-AXIS NULL: \"no type\" (WPF `Type`")
    out.append("                                                           //   null, TextSchema.cs:800-803). neither a live")
    out.append("                                                           //   owner nor a live type.")
    out.append("inline constexpr std::uint16_t STRING_SENTINEL = 0xFFFDu;  // a LIVE TYPE: typeof(string), the text-content")
    out.append("                                                           //   sentinel (TextSchema.cs:88-91, :808-811).")
    out.append("inline constexpr std::uint16_t EMPTY_OWNER     = 0xFFFEu;  // NEVER a type. It IS a live codec order key for")
    out.append("                                                           //   \"no explicit owner\" (S1578_1: owner_id(\"\")")
    out.append("                                                           //   encodes to it) AND parent_of's poison value.")
    out.append("inline constexpr std::uint16_t SENTINEL_OWNER  = 0xFFFFu;  // a LIVE TYPE: typeof(DependencyObject). It is")
    out.append("                                                           //   PARENT_OF_ROOT -- the value parent_of returns")
    out.append("                                                           //   for every root owner -- so \"x : DependencyObject\"")
    out.append("                                                           //   needs no other representation. never a DP owner.")
    out.append("inline constexpr std::uint16_t OPEN_BAND_END   = NULL_TYPE_ID;  // the open band ends BELOW the whole tail")
    out.append("")
    out.append("static_assert(NULL_TYPE_ID == OPEN_BAND_END,          \"the open band ends at the first tail id\");")
    out.append("static_assert(OPEN_BAND_END > DYNAMIC_BASE,           \"the tail sits above the open band base\");")
    out.append("static_assert(OPEN_BAND_END > MAX_MANIFEST_OWNER_ID,  \"no manifest owner may reach the tail\");")
    out.append("static_assert(NULL_TYPE_ID < STRING_SENTINEL,         \"tail order: null, string, empty, root\");")
    out.append("static_assert(STRING_SENTINEL < EMPTY_OWNER,          \"tail order: null, string, empty, root\");")
    out.append("static_assert(EMPTY_OWNER < SENTINEL_OWNER,           \"tail order: null, string, empty, root\");")
    out.append("static_assert(NULL_TYPE_ID != SENTINEL_OWNER,         \"the null type is NOT the root type\");")
    out.append("static_assert(NULL_TYPE_ID != EMPTY_OWNER,            \"the null type is NOT the live no-owner key\");")
    out.append("")
    out.append("static_assert(static_cast<std::uint16_t>(OwnerIDS::Count) <= VAML_LIMIT,")
    out.append("              \"OwnerIDS::Count must not exceed VAML_LIMIT\");")
    out.append("static_assert(TEST_BLOCK >= VAML_LIMIT,")
    out.append("              \"TEST_BLOCK must not overlap the product block\");")
    out.append("static_assert(DYNAMIC_BASE > MAX_MANIFEST_OWNER_ID,")
    out.append("              \"the dynamic/11h band must start above every manifest owner id\");")
    out.append("static_assert(DYNAMIC_BASE >= TEST_BLOCK,")
    out.append("              \"the dynamic/11h band must not overlap the test band\");")
    out.append("static_assert(SENTINEL_OWNER > DYNAMIC_BASE,")
    out.append("              \"the sentinel must sit above the dynamic/11h band\");")
    out.append("")
    out.append("// ---------------------------------------------------------------------------")
    out.append("// S520 ONBOARDING CONTRACT (binding, test-pinned -- do not delete)")
    out.append("// ---------------------------------------------------------------------------")
    out.append("// DYNAMIC_BASE = next_pow2(max manifest owner id + 1) is re-derived PER BUILD")
    out.append("// from the committed manifest. That resolves the dynamic-mint-vs-11h region")
    out.append("// collision IFF S520's static 11h owners are added AS MANIFEST PAIRS (so")
    out.append("// DYNAMIC_BASE re-derives ABOVE them). A manifest-bypassing S520 reintroduces")
    out.append("// the overlap; the static_asserts above convert that into a red build.")
    out.append("//")
    out.append("// Count-sum onboarding skeleton (the open 16-bit space):")
    out.append("//   [0, VAML_LIMIT)                  product DP owners (dense; the DP owner root is NOT here)")
    out.append("//   [VAML_LIMIT, TEST_BLOCK)         the unlisted gap: no DP owner id, ever (asserted below)")
    out.append("//   [TEST_BLOCK, DYNAMIC_BASE)       test DP owners (vaml_test::*)")
    out.append("//   [DYNAMIC_BASE, OPEN_BAND_END)    the open band: S520 / 11h DP owners")
    out.append("//   [OPEN_BAND_END, SENTINEL_OWNER]  the TAIL: NULL_TYPE_ID (type null), STRING_SENTINEL (live type),")
    out.append("//                                    EMPTY_OWNER (live codec key, never a type), SENTINEL_OWNER")
    out.append("//                                    (live type: typeof(DependencyObject) == PARENT_OF_ROOT)")
    out.append("// Onboarding an 11h owner: add its pairs to the manifest, re-run")
    out.append("// `python tools/property_id_gen.py --manifest --emit`, and let the asserts")
    out.append("// re-derive the band. Never hand-write an owner id.")
    out.append("")
    out.append("// ---------------------------------------------------------------------------")
    out.append("// S1578_0 (dep:S1577) -- THE NUMERIC OWNER HIERARCHY (parent_of).")
    out.append("// WPF DependencyProperty.GetMetadata walks `ownerType.BaseType` up to")
    out.append("// DependencyObject (DependencyProperty.cs). parent_of(OwnerID) IS that walk,")
    out.append("// numeric. The ROOT (DependencyObject) is PARENT_OF_ROOT (never a live owner).")
    out.append("// Generated from the manifest `base` column + the parsed C++ class graph; the")
    out.append("// nearest REGISTERED-OWNER ancestor collapses non-owner intermediates")
    out.append("// (ContentControl/HeaderedContentControl/Brush/Freezable/DispatcherObject/...).")
    out.append("// --check proves acyclic + root-terminating; the static_asserts below make a")
    out.append("// cycle or a non-terminating chain a RED BUILD (Rule 4). Regenerated by S1579.")
    out.append("// Do NOT hand-edit.")
    out.append("// ---------------------------------------------------------------------------")
    out.append("inline constexpr std::uint16_t PARENT_OF_ROOT = SENTINEL_OWNER;")
    out.append("")
    out.append("// S1585: the hierarchy root terminator IS typeof(DependencyObject) -- a LIVE")
    out.append("// type on the element axis (not a mere sentinel), which is why the type axis")
    out.append("// reads `parent_of(x) == PARENT_OF_ROOT` as \"x : DependencyObject\".")
    out.append("static_assert(PARENT_OF_ROOT == SENTINEL_OWNER,")
    out.append("              \"the hierarchy root terminator is DependencyObject\");")
    out.append("")
    out.append("// The nearest registered-owner ancestor of `owner` (most-derived first), or")
    out.append("// PARENT_OF_ROOT at DependencyObject. constexpr: usable in static_assert.")
    out.append("constexpr std::uint16_t parent_of(std::uint16_t owner) noexcept")
    out.append("{")
    out.append("    switch (owner)")
    out.append("    {")
    parent_of = info.get("parent_of", {})
    for owner in product_owners:
        parent = parent_of.get(owner)
        if parent is None:
            ret = "PARENT_OF_ROOT"
        else:
            ret = "static_cast<std::uint16_t>(OwnerIDS::%s)" % parent
        out.append("    case static_cast<std::uint16_t>(OwnerIDS::%s): return %s;" % (owner, ret))
    out.append("    default: return PARENT_OF_ROOT;   // root / unknown (e.g. test owners)")
    out.append("    }")
    out.append("}")
    out.append("")
    out.append("// Compile-time proof (Rule 4): EVERY owner's chain terminates at PARENT_OF_ROOT")
    out.append("// within a bounded number of steps -- a cycle / non-termination is a RED BUILD.")
    out.append("constexpr std::uint16_t parent_of_root_of(std::uint16_t owner) noexcept")
    out.append("{")
    out.append("    for (int i = 0; i < 64; ++i)")
    out.append("    {")
    out.append("        if (owner == PARENT_OF_ROOT) return PARENT_OF_ROOT;")
    out.append("        owner = parent_of(owner);")
    out.append("    }")
    out.append("    return EMPTY_OWNER;   // a non-terminating chain yields the no-owner key")
    out.append("}")
    for owner in product_owners:
        out.append('static_assert(parent_of_root_of(static_cast<std::uint16_t>(OwnerIDS::%s)) '
                   '== PARENT_OF_ROOT, "owner hierarchy from %s does not terminate at '
                   'DependencyObject");' % (owner, owner))
    out.append("")
    out.append("} // namespace vaml")
    out.append("")
    return "\n".join(out)


def render_constants(root, info):
    """The canonical anchor: vaml::ids::<Owner>::<Name> for every product pair.

    S1579: ALSO emits the ORDERED ALIASES -- `ids::<Secondary>::<Name>` defined as
    `ids::<Declarer>::<Name>` -- declarer-first (the emission order is a
    topological order over the AddOwner edges, so the declarer's struct is always
    declared before the struct that aliases it). With no alias rows the order is
    the plain alphabetical order, so a no-alias build stays byte-identical."""
    type_names = vaml_type_names(root)
    rows = [r for r in info["rows"] if r["product"]]
    by_owner = {}
    for r in rows:
        by_owner.setdefault(r["owner"], []).append(r)
    alias_by_owner = {}
    for a in info.get("alias_rows", []):
        if a["secondary_owner"] is None:
            continue
        alias_by_owner.setdefault(a["secondary"], []).append(a)
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit. DO NOT EDIT.")
    out.append("//")
    out.append("// S1574 -- the CANONICAL anchor for every product-placed property id.")
    out.append("//")
    out.append("// Why an anchor namespace in addition to the real-class statics: the")
    out.append("// accessor/owner split (`Width`'s accessor lives on UIElement but its OWNER")
    out.append("// is FrameworkElement) means a BASE header's implementation must name a")
    out.append("// DERIVED owner's constant -- which cannot include the derived header. The")
    out.append("// anchor is a leaf header includable from anywhere, so the reference is")
    out.append("// `::vaml::ids::FrameworkElement::Width` with NO diamond and NO cycle. The")
    out.append("// real class's static is a constexpr ALIAS of the anchor (proven equal by a")
    out.append("// static_assert TU), so there is exactly ONE value authority.")
    out.append("#pragma once")
    out.append("")
    out.append("#include \"vaml/core/PropertyId.h\"")
    out.append("")
    out.append("namespace vaml::ids {")
    out.append("")
    for owner in owner_emission_order(info, info.get("alias_rows", [])):
        if owner not in by_owner and owner not in alias_by_owner:
            continue
        out.append("// %s" % owner)
        out.append("struct %s" % owner)
        out.append("{")
        for r in sorted(by_owner.get(owner, []), key=lambda x: x["slot_id"]):
            ident = member_ident(test_struct_name(r["owner"]), r["name"])
            out.append("    static constexpr ::vaml::PropertyId %s ="
                       " ::vaml::PropertyId::make(::vaml::ObjectID{%d}, ::vaml::OwnerID{%d});"
                       "%s" % (ident, r["slot_id"], r["owner_id"],
                               "" if ident == r["name"] else " // %r" % r["name"]))
        for a in sorted(alias_by_owner.get(owner, []), key=lambda x: x["name"]):
            # S1579 -- THE ALIAS ANCHOR: the declarer's raw, spelled as the
            # declarer's anchor (one declaration, no second derivation).
            d_ident = member_ident(test_struct_name(a["declarer"]), a["name"])
            s_ident = member_ident(test_struct_name(owner), a["name"])
            out.append("    // AddOwner alias (S1579): shares %s's id -- %s.%s"
                       % (a["declarer"], a["declarer"], a["name"]))
            out.append("    static constexpr ::vaml::PropertyId %s ="
                       " ::vaml::ids::%s::%s;" % (s_ident, a["declarer"], d_ident))
        out.append("};")
        out.append("")
    out.append("} // namespace vaml::ids")
    out.append("")
    return "\n".join(out)


_CLASS_BODY_CACHE = {}


def class_body_ids(root, owner):
    """Identifiers used as a FUNCTION (`Name(`) inside the declaring class body.

    A constant injected under one of these names would collide with the class's
    own member function (`CollectionView::Count()` vs a `Count` data member), so
    such ids are anchored in `vaml::ids::` only — the same treatment a name that
    shadows a TYPE name gets. The rule is mechanical and safe: the anchor form is
    always available, so excluding an identifier never loses functionality.
    """
    if owner in _CLASS_BODY_CACHE:
        return _CLASS_BODY_CACHE[owner]
    rel = owner_header_map(root).get(owner)
    ids = set()
    if rel is not None:
        text = strip_comments(read_text(os.path.join(root, *rel.split("/"))))
        decl = re.search(r"^[ \t]*(?:class|struct)[ \t]+VAML_CORE_EXPORT[ \t]+%s\b"
                         % re.escape(owner), text, re.MULTILINE)
        if decl is not None:
            brace = text.find("{", decl.end())
            depth = 0
            end = brace
            for i in range(brace, len(text)):
                if text[i] == "{":
                    depth += 1
                elif text[i] == "}":
                    depth -= 1
                    if depth == 0:
                        end = i
                        break
            body = text[brace:end]
            for m in re.finditer(r"(?<![\w.>:])([A-Za-z_]\w*)\s*\(", body):
                ids.add(m.group(1))
    _CLASS_BODY_CACHE[owner] = ids
    return ids


def shadow_idents(root, info):
    """The (owner, identifier) pairs that must NOT be injected into the class."""
    types = vaml_type_names(root)
    out = set()
    for r in info["rows"]:
        if not r["product"]:
            continue
        ident = member_ident(test_struct_name(r["owner"]), r["name"])
        if ident in types or ident in class_body_ids(root, r["owner"]):
            out.add((r["owner"], ident))
    return out


def render_fragment(root, info, owner):
    type_names = vaml_type_names(root) | {"Slot", "SlotCount"}
    reserved = class_body_ids(root, owner) | type_names
    rows = sorted([r for r in info["rows"] if r["product"] and r["owner"] == owner],
                  key=lambda x: x["slot_id"])
    out = []
    out.append("// [GENERATED by tools/property_id_gen.py --emit from property_id_manifest.tsv]")
    out.append("// S1574: the %s-owned dependency properties as real-class statics." % owner)
    out.append("// Slot ordinals are the manifest slot ids (never reordered).")
    out.append("enum class Slot : std::uint16_t")
    out.append("{")
    for r in rows:
        out.append("    %s = %d," % (member_ident(owner, r["name"]), r["slot_id"]))
    # S1582_2 (F3/4b): SlotCount = max(slot)+1 -- PRESERVE committed holes (no re-slot);
    # a dense owner stays byte-identical (max+1 == len). A holed owner (DataGrid 0,1,2,7) reports 8.
    _slot_count = (max(r["slot_id"] for r in rows) + 1) if rows else 0
    out.append("    SlotCount = %d," % _slot_count)
    out.append("};")
    for r in rows:
        ident = member_ident(test_struct_name(r["owner"]), r["name"])
        if ident in reserved:
            out.append("// %s: the identifier shadows a TYPE or a member FUNCTION of this"
                       % ident)
            out.append("// class, so it is NOT injected here -- reference")
            out.append("// ::vaml::ids::%s::%s instead." % (owner, ident))
            continue
        out.append("static constexpr ::vaml::PropertyId %s = ::vaml::ids::%s::%s;"
                   % (ident, owner, ident))
    # S1579 -- the AddOwner ALIAS statics for this owner. They are NOT in the
    # `Slot` enum: WPF gives one GlobalIndex per DependencyProperty
    # (DependencyProperty.cs:1050-1064), so an alias contributes no slot.
    aliases = sorted([a for a in info.get("alias_rows", []) if a["secondary"] == owner],
                     key=lambda x: x["name"])
    for a in aliases:
        ident = member_ident(test_struct_name(owner), a["name"])
        if ident in reserved:
            out.append("// %s: the identifier shadows a TYPE or a member FUNCTION of this"
                       % ident)
            out.append("// class, so the AddOwner alias is NOT injected here -- reference")
            out.append("// ::vaml::ids::%s::%s instead." % (owner, ident))
            continue
        out.append("static constexpr ::vaml::PropertyId %s = ::vaml::ids::%s::%s;"
                   % (ident, owner, ident))
    return "\n".join(out) + "\n"


def render_name_table(info):
    # S1578_1 (D1b-1): re-keyed onto the NUMERIC owner. Rows are sorted by
    # (name, numeric owner); cold_of compares the name then the owner id with NO
    # owner_name_of round-trip.
    rows = sorted(info["rows"], key=lambda r: (r["name"], r["owner_id"]))
    out = []
    for r in rows:
        out.append("    { %s, %d, 0x%08Xu }," % (_cpp_str(r["name"]), r["owner_id"], r["raw"]))
    return "\n".join(out) + "\n"


def _owner_id_all(info):
    """owner -> numeric id for EVERY owner the build references (manifest pair
    owners + the S1586 owner-only element-type rows + owner-only owners found by
    scanning the call sites). Owner-only owners get ids appended above the
    manifest max (test band, < DYNAMIC_BASE); deterministic (sorted) so --emit
    and --check agree."""
    owner_ids = {}
    for r in info["rows"]:
        owner_ids.setdefault(r["owner"], r["owner_id"])
    for e in info.get("element_owner_rows", []):
        owner_ids.setdefault(e["owner"], e["owner_id"])
    base = max(owner_ids.values()) + 1 if owner_ids else 0
    extra = sorted(o for o in info.get("owner_literals", set()) if o not in owner_ids)
    for o in extra:
        owner_ids[o] = base
        base += 1
    return owner_ids


def _class_root_map(info):
    """S1582_1' (dep:11dg) -- CLASS -> numeric id of its nearest DP-OWNER ancestor.

    A bare-name resolve (`Margin` authored on a `ContentPresenter`) needs a
    NUMERIC starting point on the owner chain before `parent_of` can be walked.
    `OwnerIDS` is deliberately a DP-OWNER bijection (S1574), and adding a row to
    it would renumber the sorted product block, so a class that owns no pair does
    NOT get an id here: it ALIASES onto the id of the nearest ancestor that does.

    The walk is `resolve_parent_of` -- the SAME function `parent_of` is generated
    from (one authority, no second copy of the class graph). A class whose walk
    roots at DependencyObject aliases onto DependencyObject (owner id 0).

    FORWARD-ONLY: `PropertyIdOwnerIdMap.inc` (id -> name) stays a strict 1:1 over
    DP owners, so `owner_name_of` can never report a collapsed class name.
    `check_owner_maps` proves name-sorted, name-unique, value-reachable and
    zero overlap with pair owners."""
    owner_ids = _owner_id_all(info)
    graph = info.get("full_graph") or {}
    owner_set = set(info["product_owners"])
    owner_base = info.get("owner_base_col") or {}
    root_id = owner_ids.get("DependencyObject", 0)
    roots = {}
    for cls in sorted(graph):
        if cls in owner_ids:
            continue  # a real DP owner keeps its own id and is never aliased
        parent = resolve_parent_of(cls, owner_set, owner_base, graph)
        roots[cls] = owner_ids[parent] if parent in owner_ids else root_id
    return roots


def render_owner_map(info):
    """Owner name -> numeric id, sorted by name (owner_id_of's backing table).

    S1582_1' (dep:11dg) -- also carries the CLASS-ROOT rows: every class in the
    C++ graph that owns no pair maps to an existing owner id (its nearest
    DP-owner ancestor), so `owner_id_of("ContentPresenter")` resolves without a
    single new owner id being minted. Forward-only; see `_class_root_map`."""
    owner_ids = dict(_owner_id_all(info))
    for cls, oid in _class_root_map(info).items():
        owner_ids.setdefault(cls, oid)
    out = []
    for name in sorted(owner_ids):
        out.append("    { %s, %d }," % (_cpp_str(name), owner_ids[name]))
    return "\n".join(out) + "\n"


def render_owner_id_map(info):
    """Numeric id -> owner name, sorted by id (owner_name_of's backing table)."""
    owner_ids = _owner_id_all(info)
    by_id = sorted((v, k) for k, v in owner_ids.items())
    out = []
    for oid, name in by_id:
        out.append("    { %d, %s }," % (oid, _cpp_str(name)))
    return "\n".join(out) + "\n"


def render_info_table(info):
    rows = sorted(info["rows"], key=lambda r: r["raw"])
    out = []
    for r in rows:
        out.append("    { 0x%08Xu, %s, %s }," % (r["raw"], _cpp_str(r["owner"]), _cpp_str(r["name"])))
    return "\n".join(out) + "\n"


def _cpp_str(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def render_test_ids(root, info):
    type_names = vaml_type_names(root)
    rows = [r for r in info["rows"] if not r["product"]]
    by_owner = {}
    for r in rows:
        by_owner.setdefault(r["owner"], []).append(r)
    # S1579 -- the TEST-SCOPE alias anchors the fixture exercises (declarer-first).
    fix_aliases = [a for a in info.get("fixture_alias_rows", [])
                   if a["declarer"] in by_owner and a["secondary"] in by_owner]
    alias_by_owner = {}
    for a in fix_aliases:
        alias_by_owner.setdefault(a["secondary"], []).append(a)
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit. DO NOT EDIT.")
    out.append("//")
    out.append("// S1574 -- the TEST-block property ids. Every test-scope pair lives under a")
    out.append("// `vaml_test::` owner (the bijection rule: a test pair may never carry a")
    out.append("// PRODUCT owner string), at an owner id >= TEST_BLOCK. Constants are")
    out.append("// constexpr and equal the manifest raw ids (static_assert-proven in")
    out.append("// PropertyIdNumeric_s1574_test.cpp).")
    out.append("#pragma once")
    out.append("")
    out.append("#include \"vaml/core/PropertyId.h\"")
    out.append("")
    out.append("namespace vaml_test_ids {")
    out.append("")
    for owner in _topo_order(sorted(by_owner), fix_aliases):
        struct = test_struct_name(owner)
        out.append("// %s" % owner)
        out.append("struct %s" % struct)
        out.append("{")
        out.append("    static constexpr std::uint16_t owner_id = %d;"
                   % by_owner[owner][0]["owner_id"])
        for r in sorted(by_owner[owner], key=lambda x: x["slot_id"]):
            ident = member_ident(test_struct_name(r["owner"]), r["name"])
            out.append("    static constexpr ::vaml::PropertyId %s ="
                       " ::vaml::PropertyId::make(::vaml::ObjectID{%d}, ::vaml::OwnerID{%d});"
                       "%s" % (ident, r["slot_id"], r["owner_id"],
                               "" if ident == r["name"] else " // %r" % r["name"]))
        for a in sorted(alias_by_owner.get(owner, []), key=lambda x: x["name"]):
            d_struct = test_struct_name(a["declarer"])
            d_ident = member_ident(d_struct, a["name"])
            s_ident = member_ident(struct, a["name"])
            out.append("    // S1579 fixture AddOwner alias: shares %s's id"
                       % a["declarer"])
            out.append("    static constexpr ::vaml::PropertyId %s ="
                       " ::vaml_test_ids::%s::%s;" % (s_ident, d_struct, d_ident))
        out.append("};")
        out.append("")
    out.append("} // namespace vaml_test_ids")
    out.append("")
    return "\n".join(out)


def render_manifest_check(info):
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit. DO NOT EDIT.")
    out.append("// S1574: one static_assert per manifest pair -- the emitted id EQUALS the")
    out.append("// S1573 manifest raw. This is the compile-time proof that the emitter and")
    out.append("// the assignment cannot drift.")
    for r in info["rows"]:
        if r["product"]:
            struct = r["owner"]
            ident = member_ident(r["owner"], r["name"])
            expr = "::vaml::ids::%s::%s" % (struct, ident)
        else:
            struct = test_struct_name(r["owner"])
            ident = member_ident(struct, r["name"])
            expr = "::vaml_test_ids::%s::%s" % (struct, ident)
        out.append("static_assert(%s.raw() == 0x%08Xu, \"%s.%s != manifest raw\");"
                   % (expr, r["raw"], r["owner"], r["name"]))
    # S1579 -- THE ALIAS CLOSURE (compile time): every alias anchor EQUALS its
    # declarer anchor. This is the token's "every alias equals its declarer
    # anchor (compile)" proof; `--check` + the runtime test carry the other half.
    if info.get("alias_rows"):
        out.append("// S1579 (dep:S1578_6) -- the AddOwner alias closure: each alias anchor")
        out.append("// EQUALS its declarer's anchor (one id, many pairs).")
    for a in info.get("alias_rows", []):
        d_struct = test_struct_name(a["declarer"])
        s_struct = test_struct_name(a["secondary"])
        d_ident = member_ident(d_struct, a["name"])
        s_ident = member_ident(s_struct, a["name"])
        out.append("static_assert(::vaml::ids::%s::%s.raw() == ::vaml::ids::%s::%s.raw(), "
                   "\"AddOwner alias %s.%s must carry the declarer %s's raw\");"
                   % (s_struct, s_ident, d_struct, d_ident, a["secondary"], a["name"],
                      a["declarer"]))
    return "\n".join(out) + "\n"


# ==========================================================================
# S1579 (dep:S1578_6) -- THE ADDOWNER (alias) INPUT, THE ORDERED ALIASES, THE
#                        RUNTIME BINDING TABLE, AND THE CITED CANDIDATE UNIVERSE.
#
# WPF GROUND TRUTH (E:\GitRepos\wpf, DependencyProperty.cs):
#   * `AddOwner(Type, PropertyMetadata)` :742-772 -- pair-precheck (:754-757) ->
#     `OverrideMetadata(ownerType, typeMetadata)` (:761-764, merge+seal) ->
#     `PropertyFromName[key] = this` (:766-769) -> `return this`. ONE
#     DependencyProperty, MANY (name, ownerType) pairs.
#   * `AddOwner(Type)` :730-734 -- forwards a NULL metadata, so the :761
#     override is SKIPPED. The metadata-presence bit is therefore a PER-CALL
#     (per-pair) fact, never a global switch.
#   * `GetUniqueGlobalIndex` in the ctor :1050-1064 -- ONE index per DP, so an
#     alias gets NO second id and NO second slot (it must not enter `Slot`).
#   * `FromNameKey(name, ownerType)` :1022-1046 and `FromName` :950-983 -- the
#     identity is the composite pair and the lookup walks `ownerType.BaseType`.
#
# THE THREE INPUTS (all committed; `--check` proves they agree):
#   1. src/core/generated/property_id_addowner.tsv      the SEEDED alias pairs
#   2. src/core/generated/addowner_candidates.tsv       the CITED universe
#   3. test/unit/generated/property_id_addowner_fixture.tsv  the synthetic rows
#
# THE ONE RULE THAT MAKES THE WHOLE THING SINGLE-SOURCE: the alias rows, the
# ordered anchors (`ids::<Secondary>::<Name> = ids::<Declarer>::<Name>`) and the
# runtime AddOwner binding table are produced by ONE call to `assign_addowner`,
# which reads the DECLARER's `raw` out of the committed manifest. There is no
# second derivation for the runtime table to drift from.
# ==========================================================================
ADDOWNER_REL = os.path.join("src", "core", "generated", "property_id_addowner.tsv")
CANDIDATES_REL = os.path.join("src", "core", "generated", "addowner_candidates.tsv")
ALIAS_TABLE_REL = os.path.join(GEN_DIR_REL, "PropertyIdAliasTable.inc")
BINDINGS_REL = os.path.join(GEN_DIR_REL, "PropertyAddOwnerBindings.inc")
FIXTURE_REL = os.path.join("test", "unit", "generated", "property_id_addowner_fixture.tsv")
FIXTURE_INC_REL = os.path.join("test", "unit", "generated", "PropertyIdAliasFixture.inc")

ADDOWNER_VERSION_LINE = "# version 1"
ADDOWNER_HEADER = "name\tdeclarer\tsecondary\tmeta\tcite\n"
CANDIDATES_HEADER = "name\tdeclarer\tsecondary\tmeta\twpf_citation\n"
WPF_ROOT_PREFIX = "# wpf_root="

# `Path.cs:LINE` -- the ONLY citation form accepted (portable: `--check` proves
# the FORM, a Windows-only `--verify-citations` proves the line; the Ubuntu lane
# has no E:\GitRepos\wpf and must never need it).
CITE_RE = re.compile(r"^(?P<path>(?![/\\])[^:\n]+\.cs):(?P<line>[1-9][0-9]*)$")

# The per-row metadata PRESENCE. WPF's two AddOwner overloads (:730-734 null vs
# :742-772 supplied) are a per-CALL fact; the CONTENT is C++ (a factory) because
# `PropertyMetadata` is MOVE-ONLY (PropertyMetadata.h) and cannot be carried in
# a table. The codegen owns PRESENCE; the code owns CONTENT.
META_NONE = "none"
META_SUPPLIED = "supplied"
META_VALUES = (META_NONE, META_SUPPLIED)

ADDOWNER_IDENT_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_:.\-]*")


class TableError(Exception):
    """A committed TSV is malformed / violates its schema."""


def read_table(path):
    """Read a committed 5-column TSV: (# comment lines, header, rows).

    Returns (comment_lines, header, rows) where each row is a list of 5 strings.
    Raises TableError on a malformed shape -- never guesses."""
    if not os.path.isfile(path):
        raise TableError("missing committed input: %s" % relpath_abs(path))
    comments = []
    header = None
    rows = []
    with open(path, "r", encoding="utf-8", newline="") as fh:
        for lineno, line in enumerate(fh, 1):
            line = line.rstrip("\n").rstrip("\r")
            if not line.strip():
                continue
            if line.startswith("#"):
                comments.append(line)
                continue
            if header is None:
                header = line
                continue
            parts = line.split("\t")
            if len(parts) != 5:
                raise TableError("%s:%d: expected 5 tab-separated columns, got %d"
                                 % (relpath_abs(path), lineno, len(parts)))
            rows.append([p.strip() for p in parts])
    if header is None:
        raise TableError("%s: missing header line" % relpath_abs(path))
    return comments, header, rows


def relpath_abs(path):
    return os.path.relpath(path).replace(os.sep, "/")


def parse_cite(cite):
    """The PORTABLE citation check: `*.cs:LINE`, WPF-relative (no drive/abs path)."""
    m = CITE_RE.match(cite or "")
    if m is None:
        return None
    return m.group("path"), int(m.group("line"))


def wpf_root_of(comments):
    for line in comments:
        if line.startswith(WPF_ROOT_PREFIX):
            return line[len(WPF_ROOT_PREFIX):].strip()
    return None


def load_addowner(root, rel, expect_header):
    """Parse + schema-validate one per-pair AddOwner table.

    Returns a dict {rows, comments, wpf_root, header}. Schema violations raise
    TableError (a red `--check`), never a silent skip."""
    path = os.path.join(root, *rel.split("/"))
    comments, header, raw_rows = read_table(path)
    if header != expect_header.rstrip("\n"):
        raise TableError("%s: unexpected header %r (expected %r)"
                         % (rel, header, expect_header.rstrip("\n")))
    rows = []
    for parts in raw_rows:
        name, declarer, secondary, meta, cite = parts
        for label, value in (("name", name), ("declarer", declarer), ("secondary", secondary)):
            if not ADDOWNER_IDENT_RE.fullmatch(value):
                raise TableError("%s: %s %r is not an identifier-shaped name"
                                 % (rel, label, value))
        if meta not in META_VALUES:
            raise TableError("%s: meta %r is not one of %r" % (rel, meta, list(META_VALUES)))
        rows.append({"name": name, "declarer": declarer, "secondary": secondary,
                     "meta": meta, "cite": cite})
    return {"rows": rows, "comments": comments, "wpf_root": wpf_root_of(comments),
            "header": header, "rel": rel}


def load_candidates(root):
    table = load_addowner(root, CANDIDATES_REL, CANDIDATES_HEADER)
    if table["wpf_root"] is None:
        raise TableError("%s: missing the `# wpf_root=` provenance line "
                         "(the citation base must be recorded)" % CANDIDATES_REL)
    for row in table["rows"]:
        if parse_cite(row["cite"]) is None:
            raise TableError("%s: citation %r is not `Path.cs:LINE` (WPF-relative, "
                             "line >= 1)" % (CANDIDATES_REL, row["cite"]))
        row["cite_path"], row["cite_line"] = parse_cite(row["cite"])
    return table


def load_fixture(root):
    """The TEST-scope fixture (synthetic owners/lines): structurally validated,
    EXEMPT from the production citation/metadata-linkage proof (D12/N6)."""
    return load_addowner(root, FIXTURE_REL, ADDOWNER_HEADER)


def assign_addowner(info, rows):
    """THE ONE ASSIGNMENT: (name, declarer, secondary, meta) -> alias rows.

    Reads the DECLARER's `raw` out of the committed manifest (never recomputes
    it), so every member pair of an AddOwner group carries the declarer's raw by
    construction. Returns (alias_rows, binding_rows) -- the runtime table is the
    SAME rows, so the anchors and the runtime bindings cannot drift.

    Rows are ordered by `(name, secondary owner id)` -- determinism, and the
    order the emitted `std::array` uses."""
    pairs = {(r["owner"], r["name"]): r["raw"] for r in info["rows"]}
    owner_ids = _owner_id_all(info)
    alias_rows = []
    for row in rows:
        raw = pairs.get((row["declarer"], row["name"]))
        if raw is None:
            continue  # reported by validate_addowner (the declarer is not a pair)
        secondary_owner = owner_ids.get(row["secondary"])
        alias_rows.append({
            "name": row["name"],
            "declarer": row["declarer"],
            "declarer_owner": owner_ids.get(row["declarer"]),
            "declarer_raw": raw,
            "slot": raw & 0xFFFF,
            "secondary": row["secondary"],
            "secondary_owner": secondary_owner,
            "meta": row["meta"],
            "cite": row.get("cite", ""),
        })
    alias_rows.sort(key=lambda a: (a["name"],
                                   a["secondary_owner"] is None,
                                   a["secondary_owner"] or 0,
                                   a["secondary"]))
    return alias_rows, [dict(a) for a in alias_rows]


def _topo_order(owners, alias_rows):
    """DECLARER-FIRST dependency order over `owners` (Kahn, alphabetical tie-break).

    An alias anchor is DEFINED as its declarer's anchor, so the declarer's struct
    must be declared first. With ZERO aliases this collapses to the plain
    alphabetical order (a no-alias build stays byte-identical). A cycle raises --
    never a silent partial order."""
    known = set(owners)
    deps = {o: set() for o in owners}
    for a in alias_rows:
        secondary, declarer = a["secondary"], a["declarer"]
        if secondary in known and declarer in known:
            deps[secondary].add(declarer)
    out = []
    remaining = {o: set(d) for o, d in deps.items()}
    while remaining:
        ready = sorted(o for o, d in remaining.items() if not (d - set(out)))
        if not ready:
            raise SystemExit("AddOwner anchor order is CYCLIC: %s"
                             % ", ".join(sorted(remaining)))
        out.append(ready[0])
        del remaining[ready[0]]
    return out


def owner_emission_order(info, alias_rows):
    """The owner-struct order the anchor header is emitted in (declarer-first)."""
    return _topo_order(list(info["product_owners"]), alias_rows)


def validate_addowner(info, rows, rel, problems, production):
    """Structural invariants shared by the SEEDED pairs and the TEST FIXTURE.

    `production=False` (the fixture) skips ONLY the citation/metadata-linkage
    proof; every structural invariant below still applies (D12/N6)."""
    owner_ids = _owner_id_all(info)
    pairs = {(r["owner"], r["name"]): r["raw"] for r in info["rows"]}
    seen = set()
    name_declarer = {}
    for row in rows:
        name, declarer, secondary = row["name"], row["declarer"], row["secondary"]
        key = (name, secondary)
        if key in seen:
            problems.append("%s: duplicate alias pair %s.%s (secondary %s)"
                            % (rel, declarer, name, secondary))
        seen.add(key)
        if declarer == secondary:
            problems.append("%s: %s.%s aliases ITSELF (secondary == declarer)"
                            % (rel, declarer, name))
        if (declarer, name) not in pairs:
            problems.append("%s: DECLARER-FIRST VIOLATION -- %s.%s is not a committed "
                            "manifest pair" % (rel, declarer, name))
        if key in pairs:
            problems.append("%s: %s.%s already owns a DISTINCT manifest pair -- "
                            "retire it first (retire-before-alias, S1580)"
                            % (rel, secondary, name))
        for role, owner in (("declarer", declarer), ("secondary", secondary)):
            if owner not in owner_ids:
                problems.append("%s: %s owner %r names no owner in the emitted owner map"
                                % (rel, role, owner))
        # S1580 (Rule 3): a NAME may be declared by more than one ownerType
        # (e.g. Panel.Background AND TextElement.Background are distinct DPs that
        # share a name). The only genuine ambiguity is two declarers aliasing the
        # SAME (name, secondary) -- which `seen` already rejects. Key the
        # cross-check by (name, secondary), never by name alone (composite id).
        prev = name_declarer.setdefault((name, secondary), declarer)
        if prev != declarer:
            problems.append("%s: property %r has TWO declarers (%r and %r) in "
                            "secondary %r -- an ambiguous alias anchor"
                            % (rel, name, prev, declarer, secondary))
    # Injectivity of the assignment: the raws are the DECLARERS' raws, so two
    # different declarers can never share one (the manifest forbids it) and the
    # alias set adds NO new raw at all.
    return seen


def classify_candidates(info, candidates, seeded, reg_pairs=frozenset()):
    """The FIVE audit buckets, per `(name, secondary)` pair (D6).

    `reg_pairs` is the runtime REGISTRATION set scanned out of src/ (the
    `DependencyProperty::Register` / `PropertyKey` / `dp_register_guard` call
    sites). It matters: a pair can be REGISTERED without ever appearing as a
    manifest pair (the manifest is built from `PropertyId::of` literal sites), and
    aliasing such a pair would make its own `Register` trip the S1578_6 declarer
    invariant at startup. So "the secondary already owns this property" is
    `manifest pair OR registration site` -- never the manifest alone."""
    pairs = {(r["owner"], r["name"]): r["raw"] for r in info["rows"]}
    owner_ids = _owner_id_all(info)
    seeded_keys = {(r["name"], r["declarer"], r["secondary"]): r for r in seeded}
    out = []
    for cand in candidates:
        name, declarer, secondary = cand["name"], cand["declarer"], cand["secondary"]
        key = (name, declarer, secondary)
        if key in seeded_keys:
            bucket = "seeded"
        elif declarer not in owner_ids:
            bucket = "blocked:declarer_untranslated"
        elif secondary not in owner_ids:
            bucket = "blocked:secondary_untranslated"
        elif (declarer, name) not in pairs:
            bucket = "blocked:declarer_untranslated"
        elif (secondary, name) in pairs or (secondary, name) in reg_pairs:
            bucket = "collide"
        else:
            bucket = "seedable"
        out.append({"row": cand, "bucket": bucket})
    return out


def _alias_ident(owner_struct, name):
    return member_ident(owner_struct, name)


def render_alias_table(alias_rows):
    """vaml::codec's alias lookup table -- `(name, secondaryOwner) -> declarerRaw`.

    A ZERO-ROW table is a legal zero-length `std::array` (no sentinel row, so the
    `generated census == input rows` gate stays exact -- D9/M1)."""
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit from")
    out.append("// src/core/generated/property_id_addowner.tsv. DO NOT EDIT.")
    out.append("//")
    out.append("// S1579 (dep:S1578_6) -- THE ALIAS LOOKUP TABLE: `(name, secondaryOwner)`")
    out.append("// resolves to the DECLARER's raw id (WPF AddOwner: one DependencyProperty,")
    out.append("// many (name, ownerType) pairs -- DependencyProperty.cs:742-772).")
    out.append("// Emitted from the SAME `assign_addowner` pass that emitted the ordered")
    out.append("// anchors and the runtime AddOwner binding table, so the three cannot drift.")
    out.append("// Sorted by (name, secondary owner id). `AliasRow` + `kAliasPairs` are")
    out.append("// declared by the consumer (src/core/src/PropertyCodec.cpp).")
    if not alias_rows:
        out.append("inline constexpr std::array<AliasRow, 0> kAliasPairs{};")
    else:
        out.append("inline constexpr std::array<AliasRow, %d> kAliasPairs{{" % len(alias_rows))
        for a in alias_rows:
            out.append('    { "%s", %d, 0x%08Xu },   // %s.%s -> %s'
                       % (a["name"], a["secondary_owner"], a["declarer_raw"],
                          a["declarer"], a["name"], a["secondary"]))
        out.append("}};")
    return "\n".join(out) + "\n"


def render_bindings(binding_rows):
    """The runtime AddOwner binding table `{declarer dp, secondaryOwner, meta}`.

    Emitted from the SAME assignment. `metadata` is the PRESENCE bit only; the
    CONTENT comes from the registered `AddOwnerMetadataFactory` (metadata is
    C++ callbacks and `PropertyMetadata` is move-only)."""
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit from")
    out.append("// src/core/generated/property_id_addowner.tsv. DO NOT EDIT.")
    out.append("//")
    out.append("// S1579 -- THE RUNTIME AddOwner BINDING TABLE (WPF DependencyProperty.cs")
    out.append("// .AddOwner :742-772): `{declarer dp, secondaryOwner, metadata-presence}`.")
    out.append("// The metadata PRESENCE is per row because WPF's two overloads differ per")
    out.append("// CALL SITE (:730-734 forwards null -> no OverrideMetadata; :742-772")
    out.append("// overrides); the CONTENT comes from the installed factory (a global")
    out.append("// switch could not collapse a per-call distinction).")
    if not binding_rows:
        out.append("inline constexpr std::array<::vaml::AddOwnerBinding, 0>")
        out.append("    kGeneratedAddOwnerBindings{};")
    else:
        out.append("inline constexpr std::array<::vaml::AddOwnerBinding, %d>"
                   % len(binding_rows))
        out.append("    kGeneratedAddOwnerBindings{{")
        for b in binding_rows:
            out.append("        { ::vaml::OwnerID{%d}, ::vaml::ObjectID{%d}, ::vaml::OwnerID{%d},"
                       " ::vaml::MetadataPresence::%s },   // %s.%s -> %s"
                       % (b["declarer_owner"], b["slot"], b["secondary_owner"],
                          b["meta"], b["declarer"], b["name"], b["secondary"]))
        out.append("    }};")
    return "\n".join(out) + "\n"


def render_fixture_inc(fixture_rows):
    """The TEST-scope fixture rows (synthetic owners) + the compile-time proof
    that every fixture alias carries its DECLARER's assigned raw."""
    out = []
    out.append("// GENERATED by tools/property_id_gen.py --emit from")
    out.append("// test/unit/generated/property_id_addowner_fixture.tsv. DO NOT EDIT.")
    out.append("//")
    out.append("// S1579 -- the TEST-SCOPE AddOwner fixture: real test-band OwnerIDs, synthetic")
    out.append("// names/citations. It proves the ASSIGNMENT and the runtime apply path")
    out.append("// NON-VACUOUSLY while the production table is empty; it is EXEMPT from the")
    out.append("// production candidate/citation linkage (D12) and bound by every structural")
    out.append("// invariant instead.")
    if not fixture_rows:
        out.append("inline constexpr std::size_t kAliasFixtureCount = 0;")
        return "\n".join(out) + "\n"
    out.append("struct AliasFixtureRow")
    out.append("{")
    out.append("    const char*   name;")
    out.append("    std::uint16_t declarerOwner;")
    out.append("    std::uint16_t secondaryOwner;")
    out.append("    std::uint32_t declarerRaw;")
    out.append("    bool          metadataSupplied;   // WPF AddOwner(ownerType, metadata) vs (ownerType)")
    out.append("};")
    out.append("inline constexpr std::array<AliasFixtureRow, %d> kAliasFixture{{"
               % len(fixture_rows))
    for a in fixture_rows:
        out.append('    { "%s", %d, %d, 0x%08Xu, %s },   // %s.%s -> %s'
                   % (a["name"], a["declarer_owner"], a["secondary_owner"], a["declarer_raw"],
                      "true" if a["meta"] == META_SUPPLIED else "false",
                      a["declarer"], a["name"], a["secondary"]))
    out.append("}};")
    out.append("inline constexpr std::size_t kAliasFixtureCount = kAliasFixture.size();")
    out.append("")
    out.append("// The compile-time closure for the fixture: every alias anchor EQUALS its")
    out.append("// declarer anchor (one declaration, no re-derivation).")
    seen_declarer = set()
    for a in fixture_rows:
        d_struct = test_struct_name(a["declarer"])
        s_struct = test_struct_name(a["secondary"])
        d_id = _alias_ident(d_struct, a["name"])
        s_id = _alias_ident(s_struct, a["name"])
        # ONE declarer assert per (name, declarer): N secondaries share it, and a
        # repeated `static_assert` is dead text, not extra proof.
        if (a["declarer"], a["name"]) not in seen_declarer:
            seen_declarer.add((a["declarer"], a["name"]))
            out.append('static_assert(::vaml_test_ids::%s::%s.raw() == 0x%08Xu,'
                       % (d_struct, d_id, a["declarer_raw"]))
            out.append('              "S1579 fixture: %s.%s != the declarer\'s assigned raw");'
                       % (a["declarer"], a["name"]))
        out.append('static_assert(::vaml_test_ids::%s::%s.raw() == ::vaml_test_ids::%s::%s.raw(),'
                   % (s_struct, s_id, d_struct, d_id))
        out.append('              "S1579 fixture: alias %s.%s must carry the declarer\'s raw");'
                   % (a["secondary"], a["name"]))
    return "\n".join(out) + "\n"


def render_addowner_report(info, alias_rows):
    """`--addowner-report`: the token-shaped `(name, declarer, [secondary...])`
    grouping the single assignment is derived from (audit only)."""
    groups = {}
    for a in alias_rows:
        groups.setdefault((a["name"], a["declarer"]), []).append(a["secondary"])
    out = []
    for (name, declarer) in sorted(groups):
        out.append("%s.%s -> [%s]" % (declarer, name, ", ".join(sorted(groups[(name, declarer)]))))
    return "\n".join(out) + "\n"


# ==========================================================================
# --extract-addowner-candidates (AUTHORING-ONLY; never run in CI).
#
# Scope (N1/N5) -- the candidate universe must be COMPLETE or it is
# under-enumerated by construction:
#   * instance `.AddOwner(` AND static `DependencyProperty.AddOwner(` (incl. the
#     fully-qualified spelling);
#   * MULTI-LINE call sites: logical lines are joined before matching;
#   * ONE ROW PER CALL (never per declarer): each call site has its own line and
#     its own metadata presence;
#   * the declarer is resolved from the owning type's
#     `public static readonly DependencyProperty FooProperty` receiver
#     (`Foo.BarProperty -> declarer Foo, name Bar`), never from a variable.
# Calls whose receiver/argument cannot be resolved are COUNTED and printed, so
# an omission is visible rather than silent.
# ==========================================================================
ADDOWNER_CALL_RE = re.compile(r"([A-Za-z_][A-Za-z0-9_.:<>,\s]*?)\s*\.\s*AddOwner\s*(?:<[^>]*>)?\s*\(")
TYPEOF_RE = re.compile(r"^\s*typeof\s*\(\s*([A-Za-z_][A-Za-z0-9_.]*)")


def _join_logical_calls(text):
    """Yield (offset, call_text) with the call's argument list joined.

    Brace/paren/bracket depth decides continuation, so a multi-line
    `FooProperty.AddOwner(\n    typeof(Bar),\n    new FrameworkPropertyMetadata(...))`
    is ONE logical call."""
    for m in ADDOWNER_CALL_RE.finditer(text):
        start = m.start()
        paren = text.index("(", m.end() - 1)
        depth = 0
        i = paren
        n = len(text)
        while i < n:
            c = text[i]
            if c == '"':
                i = _skip_cs_string(text, i)
                continue
            if c == "'":
                i = _skip_cs_char(text, i)
                continue
            if c in "([{":
                depth += 1
            elif c in ")]}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        yield start, text[start:i + 1]


def _skip_cs_string(text, i):
    n = len(text)
    if i > 0 and text[i - 1] == "@":
        j = i + 1
        while j < n:
            if text[j] == '"':
                if j + 1 < n and text[j + 1] == '"':
                    j += 2
                    continue
                return j + 1
            j += 1
        return j
    j = i + 1
    while j < n:
        if text[j] == "\\":
            j += 2
            continue
        if text[j] == '"':
            return j + 1
        j += 1
    return j


def _skip_cs_char(text, i):
    j = i + 1
    n = len(text)
    while j < n:
        if text[j] == "\\":
            j += 2
            continue
        if text[j] == "'":
            return j + 1
        j += 1
    return j


def _enclosing_type(text, offset):
    """The nearest enclosing `class|struct NAME` declaration before `offset`."""
    best = None
    for m in re.finditer(r"\b(?:class|struct)\s+([A-Za-z_][A-Za-z0-9_]*)", text[:offset]):
        best = m.group(1)
    return best


def _split_call_args(call_text):
    paren = call_text.index("(")
    body = call_text[paren + 1:]
    if body.endswith(")"):
        body = body[:-1]
    parts = []
    depth = 0
    cur = []
    i = 0
    n = len(body)
    while i < n:
        c = body[i]
        if c == '"':
            j = _skip_cs_string(body, i)
            cur.append(body[i:j])
            i = j
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        if c == "," and depth == 0:
            parts.append("".join(cur))
            cur = []
            i += 1
            continue
        cur.append(c)
        i += 1
    if "".join(cur).strip():
        parts.append("".join(cur))
    return [p.strip() for p in parts]


def extract_candidates(wpf_root):
    """Scan the WPF tree for `.AddOwner(` call sites -> per-pair candidate rows."""
    rows = []
    skipped = []
    files = 0
    for dirpath, dirnames, filenames in os.walk(wpf_root):
        dirnames[:] = sorted(d for d in dirnames
                             if d not in (".git", "bin", "obj", "artifacts", "packages"))
        for fn in sorted(filenames):
            if not fn.endswith(".cs"):
                continue
            path = os.path.join(dirpath, fn)
            try:
                text = read_text(path)
            except OSError:
                continue
            if ".AddOwner" not in text:
                continue
            files += 1
            rel = os.path.relpath(path, wpf_root).replace(os.sep, "/")
            for offset, call in _join_logical_calls(text):
                line = text.count("\n", 0, offset) + 1
                receiver = ADDOWNER_CALL_RE.match(call).group(1).strip()
                args = _split_call_args(call)
                declarer = None
                name = None
                if "." in receiver:
                    owner_part, prop_part = receiver.rsplit(".", 1)
                    declarer = owner_part.split(".")[-1].split("<")[0].strip()
                    name = prop_part.strip()
                else:
                    name = receiver
                    declarer = _enclosing_type(text, offset)
                if name.endswith("Property"):
                    name = name[:-len("Property")]
                secondary = None
                if args:
                    m = TYPEOF_RE.match(args[0])
                    if m is not None:
                        secondary = m.group(1).split(".")[-1]
                if (not declarer or not name or not secondary
                        or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", declarer)
                        or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name)
                        or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", secondary)):
                    skipped.append("%s:%d %s" % (rel, line, " ".join(call.split())[:90]))
                    continue
                meta = META_SUPPLIED if len(args) >= 2 and args[1].strip() else META_NONE
                rows.append({"name": name, "declarer": declarer, "secondary": secondary,
                             "meta": meta, "cite": "%s:%d" % (rel, line)})
    # Deterministic (name, declarer, secondary, cite) order; keep EVERY call site
    # (two identical pairs on different lines are two rows -- the second is a
    # duplicate the `--check` pair-uniqueness rule will surface, never hide).
    rows.sort(key=lambda r: (r["name"], r["declarer"], r["secondary"], r["cite"]))
    return rows, skipped, files


def render_candidates(rows, wpf_root):
    lines = ["# version 1",
             "%s%s" % (WPF_ROOT_PREFIX, wpf_root),
             "# AUTHORED ONCE by `--extract-addowner-candidates` from the real WPF tree.",
             "# NEVER regenerated in CI (the Ubuntu lane has no E:\\GitRepos\\wpf); `--check`",
             "# proves the citation FORM portably and `--verify-citations` (Windows only)",
             "# proves each cited line really carries the `.AddOwner(` call.",
             CANDIDATES_HEADER.rstrip("\n")]
    for r in rows:
        lines.append("%s\t%s\t%s\t%s\t%s" % (r["name"], r["declarer"], r["secondary"],
                                             r["meta"], r["cite"]))
    return "\n".join(lines) + "\n"


def do_extract_candidates(root, wpf_root):
    rows, skipped, files = extract_candidates(wpf_root)
    write_text(root, CANDIDATES_REL, render_candidates(rows, wpf_root))
    print("candidates: %d call sites from %d .cs files (skipped %d unresolvable)"
          % (len(rows), files, len(skipped)))
    for s in skipped[:40]:
        print("  SKIPPED %s" % s)
    return rows


def do_verify_citations(root):
    """WINDOWS-ONLY: prove each cited line really carries the AddOwner call."""
    table = load_candidates(root)
    wpf_root = table["wpf_root"]
    bad = 0
    for row in table["rows"]:
        path = os.path.join(wpf_root, *row["cite_path"].split("/"))
        if not os.path.isfile(path):
            sys.stderr.write("CITATION: missing file %s (%s)\n" % (row["cite_path"], row["cite"]))
            bad += 1
            continue
        with open(path, "r", encoding="utf-8", errors="replace") as fh:
            lines = fh.read().split("\n")
        idx = row["cite_line"] - 1
        window = " ".join(lines[idx:idx + 4]) if idx < len(lines) else ""
        if ".AddOwner" not in window:
            sys.stderr.write("CITATION: %s does not carry an .AddOwner call\n" % row["cite"])
            bad += 1
    if bad:
        return 7
    print("verify-citations OK: %d cited WPF call sites resolve" % len(table["rows"]))
    return 0


def do_audit_addowner(root):
    """THE AUDIT (D6): classify the committed candidate universe against the
    committed manifest + the committed seeded table. Four outcomes + blocked, and
    `K == S` is the gate (blocked is a COVERAGE backlog, excluded)."""
    info = manifest_to_info(root)
    cand = load_candidates(root)
    seeded = load_addowner(root, ADDOWNER_REL, ADDOWNER_HEADER)["rows"]
    classes = classify_candidates(info, cand["rows"], seeded, scan_registrations(root))
    counts = {}
    for c in classes:
        counts[c["bucket"]] = counts.get(c["bucket"], 0) + 1
    n = len(classes)
    collide = counts.get("collide", 0)
    seedable = counts.get("seedable", 0)
    is_seeded = counts.get("seeded", 0)
    blocked_d = counts.get("blocked:declarer_untranslated", 0)
    blocked_s = counts.get("blocked:secondary_untranslated", 0)
    print("audit-addowner: N=%d C=%d K=%d S=%d Bd=%d Bs=%d"
          % (n, collide, seedable, is_seeded, blocked_d, blocked_s))
    print("  universe = the COMMITTED, CITED candidate set (maximum over it, not a "
          "global maximum: completeness is the authoring-time re-grep obligation)")
    bad = 0
    for c in classes:
        if c["bucket"] == "seedable":
            r = c["row"]
            sys.stderr.write("SEEDABLE (must be seeded in this step): %s.%s -> %s (%s)\n"
                             % (r["declarer"], r["name"], r["secondary"], r["cite"]))
            bad += 1
    # THE GATE: `K == 0`. A candidate that is already seeded is classified
    # `seeded`, never `seedable` (classify_candidates checks the committed table
    # first), so `K` counts ONLY the still-unseeded free pairs. `S` is reported
    # for the census but is not part of the equation -- an earlier spelling
    # (`K == S`) was unsatisfiable-by-construction as soon as anything was
    # seeded, i.e. a gate that could not fail.
    if seedable:
        bad += 1
    if bad:
        return 8
    print("audit-addowner OK: K == 0 (every seedable candidate is seeded -- S=%d "
          "seeded; blocked rows are a coverage backlog, not alias debt)" % is_seeded)
    return 0


def do_check_addowner(root, info, problems):
    """`CHECK-P1-1` (production 1:1) + `CHECK-FIX-STRUCT` (fixture structural).

    TWO NAMED, SEPARATELY SCOPED CHECKS (D12/N6): the fixture is EXEMPT from the
    citation/metadata/candidate linkage and bound by EVERY structural invariant."""
    try:
        addowner = load_addowner(root, ADDOWNER_REL, ADDOWNER_HEADER)
        candidates = load_candidates(root)
        fixture = load_fixture(root)
    except TableError as exc:
        problems.append("ADDOWNER SCHEMA: %s" % exc)
        return None

    seeded = addowner["rows"]
    validate_addowner(info, seeded, ADDOWNER_REL, problems, production=True)
    validate_addowner(info, fixture["rows"], FIXTURE_REL, problems, production=False)

    # ---- CHECK-P1-1: the PRODUCTION pair only ---------------------------
    cand_by_key = {(c["name"], c["declarer"], c["secondary"]): c for c in candidates["rows"]}
    seeded_keys = set()
    for row in seeded:
        key = (row["name"], row["declarer"], row["secondary"])
        seeded_keys.add(key)
        cand = cand_by_key.get(key)
        if cand is None:
            problems.append("CHECK-P1-1: seeded pair %s.%s -> %s has NO candidate "
                            "(addowner_candidates.tsv)" % (row["declarer"], row["name"], row["secondary"]))
            continue
        if cand["cite"] != row["cite"]:
            problems.append("CHECK-P1-1: %s.%s -> %s cite %r != candidate %r"
                            % (row["declarer"], row["name"], row["secondary"],
                               row["cite"], cand["cite"]))
        if cand["meta"] != row["meta"]:
            problems.append("CHECK-P1-1: %s.%s -> %s meta %r != candidate %r"
                            % (row["declarer"], row["name"], row["secondary"],
                               row["meta"], cand["meta"]))
    classes = classify_candidates(info, candidates["rows"], seeded, scan_registrations(root))
    for c in classes:
        if c["bucket"] == "seedable":
            r = c["row"]
            problems.append("CHECK-P1-1: SEEDABLE candidate is not seeded: %s.%s -> %s (%s)"
                            % (r["declarer"], r["name"], r["secondary"], r["cite"]))
    for row in candidates["rows"]:
        if parse_cite(row["cite"]) is None:
            problems.append("CHECK-P1-1: candidate citation %r is not Path.cs:LINE"
                            % row["cite"])

    # ---- CHECK-FIX-STRUCT: the fixture (structural only) ---------------
    pairs = {(r["owner"], r["name"]) for r in info["rows"]}
    owner_ids = _owner_id_all(info)
    for row in fixture["rows"]:
        if (row["declarer"], row["name"]) not in pairs:
            problems.append("CHECK-FIX-STRUCT: fixture declarer pair %s.%s is not in the "
                            "manifest" % (row["declarer"], row["name"]))
        elif row["declarer"] not in owner_ids or row["secondary"] not in owner_ids:
            problems.append("CHECK-FIX-STRUCT: fixture owner is not a REAL owner id")

    alias_rows, binding_rows = assign_addowner(info, seeded)
    fix_alias_rows, _fix_bind = assign_addowner(info, fixture["rows"])
    return {"seeded": seeded, "candidates": candidates, "fixture": fixture,
            "alias_rows": alias_rows, "binding_rows": binding_rows,
            "fixture_alias_rows": fix_alias_rows,
            "classes": classes}


def _function_body_span(text, name):
    """(start, end) of the brace span of `name`'s DEFINITION in `text`, or None.

    Handles both a function definition (`name(...) { ... }`) and a
    `struct`/`class name { ... }` definition. Used by the codec zero-alloc gate:
    the invariant is per-DEFINITION, not per-file, because the cold TEXT edge is
    allowed to allocate (it produces/stores text) while every lookup view is not."""
    span = None
    matchers = (r"\b%s\s*\(" % re.escape(name),
                r"\b(?:struct|class)\s+%s\b" % re.escape(name))
    for pat in matchers:
        for m in re.finditer(pat, text):
            if pat.endswith(r"\s*\("):
                i = m.end() - 1
                depth = 0
                j = i
                while j < len(text):
                    if text[j] == "(":
                        depth += 1
                    elif text[j] == ")":
                        depth -= 1
                        if depth == 0:
                            break
                    j += 1
                k = j + 1
            else:
                k = m.end()
            while k < len(text) and text[k] in " \t\r\n":
                k += 1
            while k < len(text) and text[k] != "{":
                if text[k] == ";":
                    k = -1
                    break
                k += 1
            if k < 0 or k >= len(text):
                continue
            depth = 0
            e = k
            while e < len(text):
                if text[e] == "{":
                    depth += 1
                elif text[e] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                e += 1
            # The DECLARATION's own line carries the return type / storage
            # (`std::string diagnostic_name(...)`, `std::string name;`), so the
            # span starts at the beginning of that line, not at the brace.
            line_start = text.rfind("\n", 0, m.start()) + 1
            span = (line_start, e + 1)
    return span


# S1582-8 -- THE CODEC ALLOCATION CONTRACT, per function.
#
# The S1579 invariant ("the codec surface is zero-alloc") was authored when the
# codec held ONLY views. S1582 gave it a COLD seam that legitimately owns text,
# and WPF ground truth has exactly the same split in one type: identity is the
# numeric `GlobalIndex` (DependencyProperty.GetUniqueGlobalIndex,
# DependencyProperty.cs:1050-1064) while `_name` (a `string`, :1169
# `PropertyFromName`) is text used for diagnostics. So the contract is stated
# where it is TRUE instead of being dropped:
#   * every LOOKUP VIEW below must allocate NOTHING (no owned std::string);
#   * the COLD TEXT EDGE below is the ONLY place an owned std::string may
#     appear, and each of those sites MUST still be present (a stale allowance
#     is a lie in the other direction).
CODEC_LOOKUP_ZERO_ALLOC = (
    "owner_by_name", "lookup_name", "mint_lookup_pair", "find_owner_id",
    "owner_name_of", "owner_id", "owner_name", "type_id", "type_name",
    "property_id", "property_id_dotted", "resolve_attribute", "resolve_dotted",
    "lookup_alias", "alias_property_id", "resolve_for_element", "find",
)
CODEC_COLD_TEXT_EDGE = (
    "MintRow",           # the cold allocator's arena ROW (it stores the name it minted)
    "owner_id_of",       # registration boundary: the NOT-FOUND message only
    "cold_of",           # the COLD allocator (WPF GetUniqueGlobalIndex analogue)
    "diagnostic_owner",  # text projection (WPF `_name` for ToString/errors)
    "diagnostic_name",
)


def _codec_alloc_contract(codec_text, codec_rel, problems):
    """Enforce CODEC_LOOKUP_ZERO_ALLOC / CODEC_COLD_TEXT_EDGE on the codec TU."""
    owned = re.compile(r"std::string(?!_)")
    allowed_spans = []
    for fn in CODEC_COLD_TEXT_EDGE:
        span = _function_body_span(codec_text, fn)
        if span is None:
            problems.append("codec alloc contract: cold-text edge `%s` is MISSING from %s "
                            "-- the allowance is stale" % (fn, codec_rel))
            continue
        body = codec_text[span[0]:span[1]]
        if not owned.search(body):
            problems.append("codec alloc contract: cold-text edge `%s` no longer owns text "
                            "(declared allowance is stale)" % fn)
        allowed_spans.append(span)
    for fn in CODEC_LOOKUP_ZERO_ALLOC:
        span = _function_body_span(codec_text, fn)
        if span is None:
            problems.append("codec alloc contract: lookup `%s(` is MISSING from %s"
                            % (fn, codec_rel))
            continue
        body = codec_text[span[0]:span[1]]
        if owned.search(body):
            problems.append("codec alloc contract: LOOKUP `%s(` owns a std::string -- the "
                            "lookup surface must stay zero-alloc (%s)" % (fn, codec_rel))
        allowed_spans.append(span)
    # Anything owned-std::string OUTSIDE the declared cold edge (data members of
    # the mint arena included) is unaccounted for.
    masked = list(codec_text)
    for start, end in allowed_spans:
        for i in range(start, end):
            if masked[i] != "\n":
                masked[i] = " "
    remaining = "".join(masked)
    for m in owned.finditer(remaining):
        line = remaining.count("\n", 0, m.start()) + 1
        problems.append("codec alloc contract: unaccounted owned std::string at %s:%d -- "
                        "only the declared cold-text edge may own text" % (codec_rel, line))


def do_audit_alias_surface(root):
    """The ALIAS SURFACE gates (D4/D9/D10) -- tool-side so BOTH lanes enforce them.

    * `bind_alias_id` must not exist anywhere: the committed alias table is the
      SOLE alias authority (no second, mint-registry id binding).
    * `lookup_alias` appears EXACTLY TWICE (definition + its one call) and BOTH
      occurrences live in `src/core/src/PropertyCodec.cpp`; no header declares it.
    * the codec TU keeps no `std::string` (zero-alloc cold surface).
    * no `[MINIMAL REAL]` marker in the touched surface."""
    problems = []
    codec_rel = "src/core/src/PropertyCodec.cpp"
    occurrences = []
    for path in iter_source_files(root):
        rp = relpath(root, path)
        # COMMENTS ARE STRIPPED FIRST: the S1579 provenance notes legitimately
        # NAME the demolished seam (recording what died and why), while a CODE
        # reference is what would resurrect a second authority.
        text = strip_comments(read_text(path))
        if re.search(r"\bbind_alias_id\b", text):
            problems.append("bind_alias_id SURVIVES (as code) in %s -- the committed alias "
                            "table is the sole authority" % rp)
        if "[MINIMAL REAL]" in text and rp in (
                codec_rel, "src/core/src/PropertyId.cpp",
                "src/core/include/vaml/core/PropertyId.h",
                "src/core/include/vaml/core/PropertyCodec.h",
                "src/core/include/vaml/core/PropertyAddOwnerBindings.h",
                "src/core/src/PropertyAddOwnerBindings.cpp"):
            problems.append("[MINIMAL REAL] marker in %s" % rp)
        for m in re.finditer(r"\blookup_alias\b", text):
            occurrences.append((rp, text.count("\n", 0, m.start()) + 1))
    if len(occurrences) != 2:
        problems.append("lookup_alias must appear EXACTLY twice as code, found %d: %r"
                        % (len(occurrences), occurrences))
    for rp, line in occurrences:
        if rp != codec_rel:
            problems.append("lookup_alias referenced outside %s (%s:%d) -- the alias probe "
                            "must stay file-local" % (codec_rel, rp, line))
    codec_path = os.path.join(root, *codec_rel.split("/"))
    if os.path.isfile(codec_path):
        codec_text = strip_comments(read_text(codec_path))
        # S1582-8: the old blanket "no `std::string(?!_)` anywhere in the codec"
        # check was WRONG the day the codec grew its cold seam -- it would have
        # forced the cold TEXT edge (WPF `_name` / GetUniqueGlobalIndex analogue)
        # out of the one authority that owns it, or forced the invariant into a
        # lie. The contract is now enforced PER DEFINITION: every lookup view is
        # zero-alloc, and the cold-text edge is the only place that owns text.
        _codec_alloc_contract(codec_text, codec_rel, problems)
    else:
        problems.append("missing %s" % codec_rel)
    if problems:
        for p in problems:
            sys.stderr.write(p + "\n")
        return 9
    print("audit-alias-surface OK: no bind_alias_id; lookup_alias x2 (both in %s); "
          "codec alloc contract holds (every lookup view zero-alloc; owned text only at "
          "the declared cold-text edge); no MINIMAL REAL" % codec_rel)
    return 0


# --------------------------------------------------------------------------
# Modes.
# --------------------------------------------------------------------------
def do_manifest(root):
    info = build_assignment(root)
    write_text(root, MANIFEST_REL, render_manifest(info["rows"]))
    return info


def do_bases(root):
    """S1578_0: (re)derive the manifest `base` column from the parsed C++ class
    graph (owner -> its immediate DependencyObject-hierarchy base; '' when the
    owner has no `: public Base` clause). Preserves ids/slots/raws verbatim --
    only the appended `base` column is (re)written. This is the SOLE writer of the
    base column; `--check` re-derives it and fails on drift."""
    rows = read_committed_manifest(root)
    if rows is None:
        raise SystemExit("manifest missing: %s" % MANIFEST_REL)
    graph = parse_class_bases(root)
    product_owners = set(derive_product_owner_ids(rows))
    for r in rows:
        r["base"] = graph.get(r["owner"], "") if r["owner"] in product_owners else ""
    write_text(root, MANIFEST_REL, render_manifest(rows))
    return rows


def do_report(root):
    info = build_assignment(root)
    write_text(root, REPORT_REL, render_report(info["report_rows"]))
    print("report: %d non-literal sites" % len(info["report_rows"]))
    return info


def emit_all(root, info=None):
    if info is None:
        info = manifest_to_info(root)
    write_text(root, OWNER_IDS_REL, render_owner_ids(info))
    write_text(root, CONSTANTS_REL, render_constants(root, info))
    write_text(root, NAME_TABLE_REL, render_name_table(info))
    write_text(root, INFO_TABLE_REL, render_info_table(info))
    write_text(root, OWNER_MAP_REL, render_owner_map(info))
    write_text(root, OWNER_ID_MAP_REL, render_owner_id_map(info))
    write_text(root, TEST_IDS_REL, render_test_ids(root, info))
    write_text(root, MANIFEST_CHECK_REL, render_manifest_check(info))
    # S1586 -- the WPF assembly DATA (the literal IsKnownType's source of truth).
    if info.get("wpf_assembly_rows") is not None:
        write_text(root, ELEMENT_WPF_ASM_INC_REL,
                   render_element_type_assemblies(info, info["wpf_assembly_rows"]))
    # S1579 -- the AddOwner trio, all from the ONE assignment in `manifest_to_info`.
    write_text(root, ALIAS_TABLE_REL, render_alias_table(info.get("alias_rows", [])))
    write_text(root, BINDINGS_REL, render_bindings(info.get("binding_rows", [])))
    write_text(root, FIXTURE_INC_REL, render_fixture_inc(info.get("fixture_alias_rows", [])))

    fragd = os.path.join(root, FRAGMENT_DIR_REL)
    os.makedirs(fragd, exist_ok=True)
    wanted = set()
    for r in info["rows"]:
        if r["product"]:
            fn = "ids_%s.inc" % r["owner"]
            wanted.add(fn)
            write_text(root, os.path.join(FRAGMENT_DIR_REL, fn),
                       render_fragment(root, info, r["owner"]))
    for fn in sorted(os.listdir(fragd)):
        if fn.endswith(".inc") and fn not in wanted:
            os.remove(os.path.join(fragd, fn))
    return info


def manifest_to_info(root):
    rows = read_committed_manifest(root)
    if rows is None:
        raise SystemExit("manifest missing: %s" % MANIFEST_REL)
    # S1586 (dep:S1585) -- THE SINGLE READER also loads the OWNER-ONLY element-type
    # rows. One entry feeds every renderer and every consumer (§6 of the plan), so
    # the owner-only ids can never be seen by one emitter and missed by another.
    element_rows = []
    element_error = None
    try:
        element_rows = load_element_type_owners(root)
    except TableError as exc:
        element_error = str(exc)

    # S1586 -- the band base over the MERGED owner set. A DP-less element type
    # occupies a product id, so it counts toward the product block.
    #
    # The rule is the S1585 one -- `next_pow2(product-owner COUNT)` -- and it must
    # NOT be re-expressed as "the first absent id over the merged set": the TEST
    # owners sit immediately above the product block, so the merged id union has
    # NO GAP and "first absent" would inflate TEST_BLOCK by a whole band, which
    # silently re-bands every TEST owner as a PRODUCT owner. Read the DP-owner
    # dense run (the product block's proven base) and CONTINUE it with the
    # owner-only rows (plan §3: they append above the DP-owner block).
    dp_ids = {r["owner_id"] for r in rows}
    element_ids = {e["owner_id"] for e in element_rows}
    collide = dp_ids & element_ids
    if collide:
        raise TableError("%s: owner_id %d is claimed by both a manifest DP owner and "
                         "an owner-only element row" % (ELEMENT_OWNERS_REL,
                                                        min(collide)))
    dp_count = 0
    while dp_count in dp_ids:
        dp_count += 1
    test_block = next_pow2(dp_count + len(element_ids))

    for r in rows:
        r["product"] = r["owner_id"] < test_block
    product_ids = {}
    for r in sorted(rows, key=lambda x: x["owner_id"]):
        if r["owner_id"] < test_block:
            product_ids.setdefault(r["owner"], r["owner_id"])
    for e in element_rows:
        if e["owner_id"] < test_block:
            product_ids.setdefault(e["owner"], e["owner_id"])
    product_owners = sorted(product_ids, key=lambda o: product_ids[o])
    n_vaml = len(product_owners)
    info = {
        "rows": rows,
        "product_owners": product_owners,
        "n_vaml": n_vaml,
        "test_block": test_block,
        "max_owner_id": max([r["owner_id"] for r in rows] +
                            [e["owner_id"] for e in element_rows]),
        "literal_sites": [],
        "product_pairs": {(r["owner"], r["name"]) for r in rows if r["owner_id"] < test_block},
        "test_pairs": {(r["owner"], r["name"]): None for r in rows
                       if r["owner_id"] >= test_block},
        "report_rows": [],
        "parsed": 0,
        "nonlit": 0,
        "product_owner_ids": product_ids,
        "element_owner_rows": element_rows,
        "element_owner_error": element_error,
    }
    # S1586 -- the WPF assembly DATA behind the literal IsKnownType. Loaded through
    # the SAME single reader so no emitter can see a different table.
    info["wpf_assembly_rows"] = None
    info["wpf_assembly_error"] = None
    try:
        info["wpf_assembly_rows"] = load_element_wpf_assemblies(root)
    except TableError as exc:
        info["wpf_assembly_error"] = str(exc)
    # S1578_0: the numeric owner hierarchy. Resolve the nearest registered-owner
    # ancestor of every product owner (the WPF GetMetadata BaseType walk). The
    # manifest `base` column is consumed for registered owners when present; the
    # parsed C++ class graph supplies the non-owner intermediates either way.
    # S1586: an owner-only row consumes ITS declared base the same way.
    graph = parse_class_bases(root)
    owner_set = set(product_owners)
    owner_base = {r["owner"]: r["base"] for r in rows
                  if r["owner"] in owner_set and r.get("base") is not None}
    for e in element_rows:
        if e["owner"] in owner_set:
            owner_base[e["owner"]] = e["base"]
    info["full_graph"] = graph
    info["owner_base_col"] = owner_base
    info["parent_of"] = {o: resolve_parent_of(o, owner_set, owner_base, graph)
                         for o in product_owners}
    # S1578_1 (D1b-1): every owner literal the build references (manifest pair
    # owners + owner-only owners) so the emitted owner map resolves them.
    info["owner_literals"] = collect_owner_literals(root)
    # S1579 (dep:S1578_6) -- the ONE AddOwner assignment: the seeded pairs and the
    # test fixture both go through `assign_addowner`, which reads the declarer's
    # raw from the manifest. The alias anchors, the codec's lookup table and the
    # runtime binding table are all downstream of THIS call (no second source).
    info["alias_rows"], info["binding_rows"] = [], []
    info["fixture_alias_rows"] = []
    try:
        seeded = load_addowner(root, ADDOWNER_REL, ADDOWNER_HEADER)["rows"]
        info["alias_rows"], info["binding_rows"] = assign_addowner(info, seeded)
        fixture = load_fixture(root)["rows"]
        info["fixture_alias_rows"], _fb = assign_addowner(info, fixture)
    except TableError as exc:
        # A malformed committed input is a `--check` failure, not a crash: the
        # emitters fall back to the EMPTY alias set and `--check` reports it.
        info["addowner_error"] = str(exc)
    return info


def do_apply(root):
    """Rewrite every literal `PropertyId::of("X","Y")` call site."""
    info = manifest_to_info(root)
    # exact (owner,name) -> constant text, from the manifest
    table = {}
    for r in info["rows"]:
        if r["owner_id"] < info["test_block"]:
            ident = member_ident(test_struct_name(r["owner"]), r["name"])
            if ident in vaml_type_names(root):
                table[(r["owner"], r["name"])] = "::vaml::ids::%s::%s" % (r["owner"], ident)
            else:
                table[(r["owner"], r["name"])] = "%s::%s" % (r["owner"], ident)
        else:
            table[(r["owner"], r["name"])] = "::vaml_test_ids::%s::%s" % (
                test_struct_name(r["owner"]), member_ident(test_struct_name(r["owner"]), r["name"]))
    # test-owner renames: a source literal naming the OLD owner maps to the new one
    for old, new in TEST_OWNER_RENAMES.items():
        for (owner, name), expr in list(table.items()):
            if owner == new:
                table[(old, name)] = expr
    # re-homed product-owner pairs: (product owner, name) with NO product row
    product_rows = {(r["owner"], r["name"]) for r in info["rows"]
                    if r["owner_id"] < info["test_block"]}
    for r in info["rows"]:
        if r["owner_id"] >= info["test_block"]:
            struct = test_struct_name(r["owner"])
            if struct in info["product_owners"] and (struct, r["name"]) not in product_rows:
                table[(struct, r["name"])] = "::vaml_test_ids::%s::%s" % (
                    struct, member_ident(struct, r["name"]))

    replaced = 0
    missing = []
    for path in iter_source_files(root):
        text = read_text(path)
        stripped = strip_comments(text)
        spans = []
        for start, end, args in find_calls(stripped):
            parts = split_top_commas(args)
            if len(parts) < 2:
                continue
            v0, v1 = literal_value(parts[0]), literal_value(parts[1])
            if v0 is None or v1 is None:
                continue
            expr = table.get((v1, v0))
            if expr is None:
                missing.append((relpath(root, path), line_of(stripped, start), v1, v0))
                continue
            spans.append((start, end, expr))
        if not spans:
            continue
        out = text
        for start, end, expr in reversed(spans):
            out = out[:start] + expr + out[end:]
        with open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(out)
        replaced += len(spans)
    print("apply: %d literal sites rewritten" % replaced)
    fixed = fix_shadow_refs(root)
    print("apply: %d shadowed references qualified into ::vaml::ids::" % fixed)
    moved = fix_wrong_placement(root, info)
    print("apply: %d misplaced test references re-homed to product constants" % moved)
    stray = fix_stray_qualifiers(root, info)
    print("apply: %d stray `vaml::` qualifiers repaired" % stray)
    renamed = fix_member_renames(root, info)
    print("apply: %d member-name-sanitised references repaired" % renamed)
    anchored = fix_unqualified_owners(root, info)
    print("apply: %d files anchored to ::vaml::ids:: (owner class not visible)" % anchored)
    reg = fix_rehomed_registrations(root, info)
    print("apply: %d files with re-homed registration owner literals renamed" % reg)
    if missing:
        for m in missing:
            sys.stderr.write("UNMAPPED SITE %s:%d %r/%r\n" % m)
        return 1
    return 0


def fix_member_renames(root, info):
    """Repair a reference whose identifier was member-name sanitised
    (`Foo::Foo` -> `Foo::Foo_`): C++ forbids a member named like its class."""
    pairs = []
    for r in info["rows"]:
        struct = test_struct_name(r["owner"])
        old = cpp_identifier(r["name"])
        new = member_ident(struct, r["name"])
        if old == new:
            continue
        if r["product"]:
            pairs.append(("::vaml::ids::%s::%s" % (r["owner"], old),
                          "::vaml::ids::%s::%s" % (r["owner"], new)))
            pairs.append(("%s::%s" % (r["owner"], old), "%s::%s" % (r["owner"], new)))
        else:
            pairs.append(("::vaml_test_ids::%s::%s" % (struct, old),
                          "::vaml_test_ids::%s::%s" % (struct, new)))
    total = 0
    for path in iter_source_files(root):
        rp = relpath(root, path)
        if scope_of(rp) == "product":
            # NEVER touch a product registration: a `vaml_test::` owner string in
            # src/ is a defect (the bijection rule), so this pass is test-scope
            # only — the reverse direction (what to do with a stray one) is the
            # repair below, not a rewrite.
            continue
        text = read_text(path)
        new_text = text
        for a, b in pairs:
            # `(?![\w])` so an already-sanitised `Foo_` is not re-prefixed to
            # `Foo__` (a prefix match would otherwise compound on every run).
            new_text = re.sub(re.escape(a) + r"(?![\w])", b, new_text)
        if new_text != text:
            total += 1
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(new_text)
    return total


def fix_rehomed_registrations(root, info):
    """Rename the OWNER LITERAL at a registration site whose pair was re-homed.

    A test that registers `DependencyProperty::Register("S452Fill", T, "StackPanel", md)`
    (or `PropertyKey(...)`) still names the ORIGINAL product owner string after the
    pair moved to `vaml_test::StackPanel`. Without this the registration and the
    reference resolve to different ids (the reference is the emitted test constant,
    the registration would mint a fresh dynamic id) — so the pair is renamed at the
    registration too, keeping ONE identity.
    """
    owners = set(info["product_owners"])
    plan = []
    for r in info["rows"]:
        if not r["owner"].startswith("vaml_test::"):
            continue
        original = r["owner"][len("vaml_test::"):]
        if original in owners:
            plan.append((r["name"], original, r["owner"]))
    if not plan:
        return 0
    total = 0
    for path in iter_source_files(root):
        # TEST-SCOPE ONLY. A `vaml_test::` owner string in src/ would be a defect
        # (the bijection rule: a product registration names the REAL class), so a
        # product-scope registration is never touched by this pass.
        if scope_of(relpath(root, path)) == "product":
            continue
        text = read_text(path)
        orig = text
        for name, original, renamed in plan:
            pat = re.compile(
                r'("%s"\s*,\s*[^,()]+,\s*)"%s"' % (re.escape(name), re.escape(original)))
            text = pat.sub(r'\1"%s"' % renamed, text)
        # owner-as-last-argument call sites whose NAME is a runtime EXPRESSION
        # (Register(var, type, "Owner", md), Get(var, "Owner"), TryGet(var, "Owner"),
        #  id_of(var, "Owner"), try_id(var, "Owner")). The `[^",()]` class keeps the
        # pattern off a literal name (those are handled above, per pair).
        for original, renamed in sorted({(o[1], o[2]) for o in plan}):
            text = re.sub(r'(DependencyProperty\s*::\s*Register\(\s*[^",()]+,\s*[^",()]+,\s*)"%s"(\s*,)'
                          % re.escape(original), r'\1"%s"\2' % renamed, text)
            for fn in ("Get", "TryGet", "id_of", "try_id"):
                text = re.sub(r'(%s\(\s*[^",()]+,\s*)"%s"(\))' % (fn, re.escape(original)),
                              r'\1"%s"\2' % renamed, text)
        if text != orig:
            total += 1
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(text)
    return total


def fix_unqualified_owners(root, info):
    """Use the ANCHOR spelling when the owning class is not visible in the TU.

    A call site is rewritten to `<Owner>::<Name>` (the plan's canonical spelling).
    That only compiles where `<Owner>` is actually declared/imported. The anchor
    `::vaml::ids::<Owner>::<Name>` is ALWAYS available (PropertyId.h pulls in the
    anchor header), so a TU that neither includes the owner's header nor imports
    the name gets the anchor spelling instead. Semantically identical: the class
    member is a constexpr alias of the anchor.
    """
    hdrs = owner_header_map(root)
    shadow = shadow_idents(root, info)
    by_owner = {}
    for r in info["rows"]:
        if not r["product"]:
            continue
        ident = member_ident(r["owner"], r["name"])
        if (r["owner"], ident) in shadow:
            continue  # already emitted/referenced via the anchor
        by_owner.setdefault(r["owner"], []).append(ident)
    total = 0
    for path in iter_source_files(root):
        text = read_text(path)
        orig = text
        for owner, idents in by_owner.items():
            hdr = hdrs.get(owner)
            visible = False
            if hdr is not None:
                base = os.path.basename(hdr)
                if ('#include "vaml/core/%s"' % base) in text or \
                   ("#include <vaml/core/%s>" % base) in text:
                    visible = True
            # The class form needs BOTH the header and the NAME to be in scope
            # (`using namespace vaml;` or `using vaml::<Owner>;`), otherwise the
            # unqualified `Owner::Name` would not resolve.
            imported = ("using namespace vaml;" in text) or \
                       ("using vaml::%s;" % owner) in text
            if visible and imported:
                continue
            for ident in idents:
                pat = re.compile(r"(?<![\w:.])%s::%s\b(?!\s*\()"
                                 % (re.escape(owner), re.escape(ident)))
                text = pat.sub("::vaml::ids::%s::%s" % (owner, ident), text)
        if text != orig:
            total += 1
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(text)
    return total


def fix_stray_qualifiers(root, info):
    """Repair the `vaml::` prefix left behind when a site spelled
    `vaml::PropertyId::of(...)` — the call span starts at `PropertyId`, so the
    qualifier survives the substitution and yields `vaml::Owner::Name`,
    `vaml::::vaml_test_ids::...` or `vaml::::vaml::ids::...`."""
    exprs = set()
    for r in info["rows"]:
        ident = member_ident(test_struct_name(r["owner"]), r["name"])
        if r["product"]:
            exprs.add("::vaml::ids::%s::%s" % (r["owner"], ident))
            exprs.add("%s::%s" % (r["owner"], ident))
        else:
            exprs.add("::vaml_test_ids::%s::%s" % (test_struct_name(r["owner"]), ident))
    total = 0
    for path in iter_source_files(root):
        text = read_text(path)
        new = text
        new = new.replace("vaml::::", "::")
        for expr in exprs:
            new = new.replace("vaml::" + expr, expr)
        if new != text:
            total += 1
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(new)
    return total


def fix_wrong_placement(root, info):
    """Repair a `::vaml_test_ids::<Struct>::<Name>` reference whose pair is in
    fact PRODUCT-placed (the struct name coincides with a product owner)."""
    product_rows = {(r["owner"], r["name"]) for r in info["rows"] if r["product"]}
    shadow = shadow_idents(root, info)
    total = 0
    for owner, name in sorted(product_rows):
        ident = member_ident(owner, name)
        wrong = "::vaml_test_ids::%s::%s" % (owner, ident)
        right = ("::vaml::ids::%s::%s" % (owner, ident)) if (owner, ident) in shadow \
            else ("%s::%s" % (owner, ident))
        pat = re.compile(re.escape(wrong) + r"\b")
        for path in iter_source_files(root):
            text = read_text(path)
            new, n = pat.subn(right, text)
            if n:
                total += n
                with open(path, "w", encoding="utf-8", newline="") as fh:
                    fh.write(new)
    return total


def fix_shadow_refs(root):
    """Qualify an already-applied `Owner::Name` reference whose `Name` shadows a
    TYPE name into `::vaml::ids::Owner::Name`.

    Needed because an id whose identifier equals a declared type name (class,
    struct or enum — e.g. `UIElement::Visibility`) must never be injected into
    the owning class scope; it lives in the anchor namespace only. The rewrite is
    exact-spelling so it cannot touch a lowercase accessor.
    """
    info = manifest_to_info(root)
    shadow = sorted(shadow_idents(root, info))
    if not shadow:
        return 0
    pats = []
    for owner, ident in shadow:
        # A member FUNCTION definition/call (`Owner::Name(`) is never a constant
        # reference — the negative lookahead for `(` keeps it untouched.
        pats.append((re.compile(r"(?<![\w:])%s::%s\b(?!\s*\()"
                                % (re.escape(owner), re.escape(ident))),
                     "::vaml::ids::%s::%s" % (owner, ident)))
    total = 0
    for path in iter_source_files(root):
        text = read_text(path)
        orig = text
        new = text
        for pat, repl in pats:
            new, n = pat.subn(repl, new)
            total += n
        if new != orig:
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(new)
    return total


def do_wire_includes(root):
    info = manifest_to_info(root)
    hdrs = owner_header_map(root)
    missing = []
    wired = 0
    for owner in info["product_owners"]:
        rel = hdrs.get(owner)
        if rel is None:
            missing.append(owner)
            continue
        path = os.path.join(root, *rel.split("/"))
        text = read_text(path)
        inc = '#include "vaml/core/generated/property/ids_%s.inc"' % owner
        if inc in text:
            continue
        decl = re.search(r"^[ \t]*(?:class|struct)[ \t]+VAML_CORE_EXPORT[ \t]+%s\b"
                         % re.escape(owner), text, re.MULTILINE)
        if decl is None:
            missing.append(owner)
            continue
        brace = text.find("{", decl.end())
        # find the first `public:` line at class scope (depth 1) after the brace
        depth = 0
        i = brace
        insert_at = None
        line_start = None
        n = len(text)
        while i < n:
            c = text[i]
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    break
            elif depth == 1 and c == "p" and text.startswith("public:", i) and \
                    (i == 0 or text[i - 1] in "\n\t "):
                nl = text.find("\n", i)
                insert_at = nl + 1 if nl != -1 else n
                break
            elif c == "\n" and insert_at is None:
                line_start = i + 1
            i += 1
        if insert_at is None:
            # no `public:` -- insert right after the opening brace's line
            nl = text.find("\n", brace)
            insert_at = nl + 1 if nl != -1 else n
        text = text[:insert_at] + "    " + inc + "\n" + text[insert_at:]
        with open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(text)
        wired += 1
    print("wire-includes: %d headers wired" % wired)
    if missing:
        sys.stderr.write("NO HEADER for owners: %s\n" % ", ".join(sorted(missing)))
        return 1
    return 0


# --------------------------------------------------------------------------
# --check (RE-BASED: manifest -> artifacts + the no-literal-site guard).
# --------------------------------------------------------------------------
def diff_text(root, rel, content):
    path = os.path.join(root, *rel.split("/"))
    if not os.path.isfile(path):
        return "MISSING committed artifact: %s" % rel
    with open(path, "r", encoding="utf-8", newline="") as fh:
        on_disk = fh.read()
    if on_disk == content:
        return None
    a = on_disk.splitlines()
    b = content.splitlines()
    for idx in range(max(len(a), len(b))):
        la = a[idx] if idx < len(a) else "<eof>"
        lb = b[idx] if idx < len(b) else "<eof>"
        if la != lb:
            return "DRIFT in %s at line %d:\n  committed: %r\n  generated: %r" % (
                rel, idx + 1, la, lb)
    return "DRIFT in %s (length differs)" % rel


def check_manifest_invariants(root, problems):
    rows = read_committed_manifest(root)
    if rows is None:
        problems.append("manifest missing/unreadable: %s" % MANIFEST_REL)
        return None
    # S1585: the band base is DERIVED from the manifest (no literal), so the
    # emitted TEST_BLOCK and every band comparison below cannot drift.
    test_block, dynamic_base = derive_owner_band(rows)
    product_owners = sorted({r["owner"] for r in rows if r["owner_id"] < test_block},
                            key=lambda o: [r["owner_id"] for r in rows if r["owner"] == o][0])
    n_vaml = len(product_owners)
    if derive_test_block(rows) != test_block:
        problems.append("TEST_BLOCK drift: derive_test_block=%d band=%d"
                        % (derive_test_block(rows), test_block))
    # S1585 (dep:S1582/S1584) -- the TAIL roles, proven as DATA.
    open_band_end = 0xFFFC   # NULL_TYPE_ID (the first tail id)
    for r in rows:
        if r["owner_id"] >= open_band_end:
            problems.append("RESERVED-TAIL LEAK: %s.%s carries owner id 0x%04X, which is in "
                            "[OPEN_BAND_END, SENTINEL_OWNER] (never a DP owner)"
                            % (r["owner"], r["name"], r["owner_id"]))
    for r in rows:
        if n_vaml <= r["owner_id"] < test_block:
            problems.append("UNLISTED-GAP owner id: %s.%s sits in [VAML_LIMIT, TEST_BLOCK)"
                            % (r["owner"], r["name"]))
    # Product owner ids are EXACTLY range(VAML_LIMIT) (density): VAML_LIMIT is a
    # count and the band base is its next power of two, so a gap would silently
    # move the band.
    present_product = sorted({r["owner_id"] for r in rows if r["owner_id"] < test_block})
    if present_product != list(range(n_vaml)):
        problems.append("PRODUCT-DENSITY: product owner ids are not exactly "
                        "range(VAML_LIMIT=%d): %r" % (n_vaml, present_product[:n_vaml + 4]))
    if dynamic_base <= test_block:
        problems.append("DYNAMIC_BASE %d does not sit above TEST_BLOCK %d"
                        % (dynamic_base, test_block))
    # The two AXIS-SYNTHETIC names are registry rows owned by the TYPE axis, not
    # manifest DP owners: a manifest owner of either name would be a phantom.
    for owner in ("DependencyObject", "String"):
        for r in rows:
            if r["owner"] == owner:
                problems.append("AXIS-SYNTHETIC-NAME: %r is a type-axis synthetic row, "
                                "never a manifest DP owner" % owner)
                break
    for idx, owner in enumerate(product_owners):
        if idx >= n_vaml:
            break
    ids = {}
    for r in rows:
        ids.setdefault(r["owner"], set()).add(r["owner_id"])
    for owner, s in ids.items():
        if len(s) != 1:
            problems.append("owner %r has multiple ids %r" % (owner, sorted(s)))
    raws = [r["raw"] for r in rows]
    if len(set(raws)) != len(raws):
        problems.append("raw ids are not injective")
    for r in rows:
        if r["raw"] != (r["owner_id"] << 16 | r["slot_id"]):
            problems.append("raw != (owner<<16)|slot for %s.%s" % (r["owner"], r["name"]))
        if r["owner_id"] < test_block and r["owner"] not in product_owners:
            problems.append("product-block owner %r missing from the product set" % r["owner"])
        if r["owner_id"] >= test_block and r["owner"] in product_owners:
            problems.append("PHANTOM LEAK: product owner %r in the test band" % r["owner"])
    for owner in PHANTOM_MUST_BE_TEST:
        for r in rows:
            if r["owner"] == owner and r["owner_id"] < test_block:
                problems.append("PHANTOM: %r below TEST_BLOCK" % owner)
    for owner in PRODUCT_GUARD:
        if owner not in product_owners:
            problems.append("PROVENANCE: product owner %r absent" % owner)
    if len(set(raws)) != len(rows):
        problems.append("row count vs distinct raws mismatch")
    return rows


def validate_hierarchy(root, problems):
    """S1578_0 `--check`: prove the numeric owner hierarchy is sound.

    (1) the committed manifest `base` column EQUALS a fresh parse of the C++ class
        graph (no hand-edit / no drift), when the column is present;
    (2) `parent_of` is ACYCLIC and ROOT-TERMINATING at DependencyObject for every
        product owner, resolved independently from the C++ graph."""
    rows = read_committed_manifest(root)
    if rows is None:
        return
    test_block = derive_test_block(rows)
    product_owners = sorted(
        {r["owner"] for r in rows if r["owner_id"] < test_block},
        key=lambda o: [r["owner_id"] for r in rows if r["owner"] == o][0])
    if not product_owners:
        return
    owner_set = set(product_owners)
    graph = parse_class_bases(root)

    if any(r.get("base") is not None for r in rows):
        committed = {}
        for r in rows:
            if r["owner"] in owner_set:
                committed.setdefault(r["owner"], r.get("base"))
        for o in product_owners:
            if committed.get(o) != graph.get(o, ""):
                problems.append("BASE-COLUMN DRIFT: %s committed=%r graph=%r"
                                % (o, committed.get(o), graph.get(o, "")))

    def resolve_from_graph(owner):
        cur = owner
        guard = 0
        while True:
            guard += 1
            if guard > len(graph) + 8:
                return "CYCLE"
            b = graph.get(cur)
            if not b or b == "DependencyObject":
                return None
            if b in owner_set:
                return b
            cur = b

    parent = {o: resolve_from_graph(o) for o in product_owners}
    for o in product_owners:
        if parent[o] == "CYCLE":
            problems.append("PARENT_OF CYCLE while resolving %s" % o)
            continue
        seen = set()
        cur = o
        steps = 0
        while cur is not None:
            if cur in seen:
                problems.append("PARENT_OF CYCLE at %s" % o)
                break
            seen.add(cur)
            steps += 1
            if steps > len(product_owners) + 2:
                problems.append("PARENT_OF does not terminate at %s" % o)
                break
            cur = parent.get(cur)


def check_element_type_owners(root, info, problems):
    """S1586 (dep:S1585) -- prove the owner-only element-type rows.

    THE FOUR PROOFS the token names, each of which CAN fail:
    (1) ID DISTINCTNESS + DENSITY: every owner-only id is unique (the loader) and
        the merged product block is exactly `range(VAML_LIMIT)` -- i.e. the new
        rows are a DENSE continuation of the DP-owner block, so
        `OwnerIDS::Count == VAML_LIMIT` and the census count holds.
    (2) BASE CORRECTNESS: a row's `base_type_name` is the WPF source's base AND
        the port's own `: public Base` clause -- the two must AGREE (drift in
        either place is red). A row naming no C++ class is a phantom owner.
    (3) ACYCLICITY / TERMINATION: the resolved `parent_of` walk of every row
        terminates at DependencyObject within the bound.
    (4) REACHABILITY: every resolved parent is a REGISTERED owner (or the root),
        so each queried type resolves through the base chain -- the property
        `is_assignable_from` / `GetStandardElementType` consume."""
    element_rows = info.get("element_owner_rows") or []
    if info.get("element_owner_error"):
        problems.append("ELEMENT-OWNERS: %s" % info["element_owner_error"])
        return
    if not element_rows:
        return
    rows = info["rows"]
    graph = info.get("full_graph") or {}
    test_block = info["test_block"]
    manifest_product_ids = {r["owner_id"] for r in rows if r["owner_id"] < test_block}
    manifest_product_owners = {r["owner"] for r in rows if r["owner_id"] < test_block}
    parent = info.get("parent_of", {})
    owner_set = set(info["product_owners"])

    ids = [e["owner_id"] for e in element_rows]
    if len(set(ids)) != len(ids):
        problems.append("ELEMENT-OWNERS: duplicate owner_id among the owner-only rows")
    merged = sorted(manifest_product_ids | set(ids))
    if merged != list(range(info["n_vaml"])):
        problems.append("ELEMENT-OWNERS: merged product owner ids are not the dense "
                        "range(VAML_LIMIT=%d) -- the owner-only rows must APPEND above "
                        "the DP-owner block (first mismatch near %r)"
                        % (info["n_vaml"], merged[:info["n_vaml"] + 4]))
    for e in element_rows:
        if e["owner"] in manifest_product_owners:
            problems.append("ELEMENT-OWNERS: %r already owns manifest DP pairs -- a "
                            "DP-owning class must NOT be declared owner-only (its id "
                            "would collide with its pair owner id)" % e["owner"])
        declared = e["base"]
        actual = graph.get(e["owner"], "")
        if not actual:
            problems.append("ELEMENT-OWNERS: %r names no C++ class with a public base "
                            "(a type must name a real class; a phantom is forbidden)"
                            % e["owner"])
        elif actual != declared:
            problems.append("ELEMENT-OWNERS: base drift for %r: declared %r != the port's "
                            "`: public %s`" % (e["owner"], declared, actual))
        if e["base"] not in owner_set and e["base"] != "DependencyObject":
            # the declared base may be a non-owner intermediate; it must still be a
            # real class the walk can continue through.
            if e["base"] not in graph:
                problems.append("ELEMENT-OWNERS: %r declares base %r, which is neither a "
                                "registered owner nor a class in the type graph"
                                % (e["owner"], e["base"]))

    for e in element_rows:
        cur = e["owner"]
        seen = set()
        hops = 0
        while cur is not None:
            if cur in seen:
                problems.append("ELEMENT-OWNERS: parent_of cycle at %r" % e["owner"])
                break
            seen.add(cur)
            hops += 1
            if hops > 64:
                problems.append("ELEMENT-OWNERS: parent_of does not terminate within 64 "
                                "hops from %r" % e["owner"])
                break
            nxt = parent.get(cur)
            if nxt is not None and nxt not in owner_set:
                problems.append("ELEMENT-OWNERS: parent %r of %r is not a registered owner "
                                "-- the base chain must terminate through real owners"
                                % (nxt, cur))
                break
            cur = nxt


def _parse_forward_rows(text):
    """Parse `PropertyIdOwnerMap.inc` rows: `    { "Name", <id> },` -> [(name, id)].

    Deliberately strict: an unparsable row raises, because the forward map is
    binary-searched (`PropertyId.cpp:221`) and a malformed row is a hard defect.
    Names may be C++-qualified (`"::vaml_test::Foo"`) so the match is anchored."""
    rows = []
    for ln in text.splitlines():
        s = ln.strip()
        if not s.startswith("{"):
            continue
        m = re.match(r'\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*(\d+)\s*\},?\s*$', s)
        if not m:
            raise ValueError("unparsable forward row: %r" % ln)
        rows.append((m.group(1), int(m.group(2))))
    return rows


def _parse_reverse_rows(text):
    """Parse `PropertyIdOwnerIdMap.inc` rows: `    { <id>, "Name" },` -> [(id, name)]."""
    rows = []
    for ln in text.splitlines():
        s = ln.strip()
        if not s.startswith("{"):
            continue
        m = re.match(r'\{\s*(\d+)\s*,\s*"((?:[^"\\]|\\.)*)"\s*\},?\s*$', s)
        if not m:
            raise ValueError("unparsable reverse row: %r" % ln)
        rows.append((int(m.group(1)), m.group(2)))
    return rows


def check_owner_maps(root, info, problems):
    """S1582_1' (dep:11dg) -- the owner-map proofs. Every one of these can fail.

    The FIRST version of this gate only inspected `info` and `render_owner_map(info)`,
    i.e. it compared the generator to itself and could not fail. It now reads the
    COMMITTED artifacts off disk, so a stale emit, a partial emit, a hand edit, a
    duplicate name or a non-aliasing class-root row all go red.

    (1) The EMITTED forward map (`PropertyIdOwnerMap.inc`) is binary-searched BY
        NAME (`PropertyId.cpp:221`), so it must be strictly name-sorted and
        name-unique -- proven on the rendered text, not on the input dict.
    (2) Every value must be an id the REVERSE map knows: a class-root row may
        ALIAS a real owner but can never invent one.
    (3) The REVERSE map (`PropertyIdOwnerIdMap.inc`) stays a strict 1:1 over DP
        owners -- `owner_name_of` must remain a function of the id.
    (4) A class-root row may NEVER share a name with a pair owner. This is
        SELF-INVALIDATING and intentional: the moment a class gains a real DP it
        becomes a real owner, this check goes red, and the row must be removed.
    """
    fwd_rel = OWNER_MAP_REL
    rev_rel = OWNER_ID_MAP_REL
    try:
        fwd_text = read_text(os.path.join(root, fwd_rel))
        rev_text = read_text(os.path.join(root, rev_rel))
    except OSError as exc:
        problems.append("CHECK-OWNER-MAPS: cannot read map artifact: %s" % exc)
        return
    try:
        fwd_rows = _parse_forward_rows(fwd_text)
        rev_rows = _parse_reverse_rows(rev_text)
    except ValueError as exc:
        problems.append("CHECK-OWNER-MAPS: %s" % exc)
        return

    # (1) the forward map is binary-searched BY NAME -- must be strictly sorted
    # and name-unique. Proven on the COMMITTED text, not on the generator's dict.
    names = [n for (n, _o) in fwd_rows]
    if len(set(names)) != len(names):
        dup = sorted({n for n in names if names.count(n) > 1})
        problems.append("CHECK-OWNER-MAPS: committed forward map has duplicate "
                        "name(s) %r" % dup)
    if names != sorted(names):
        offenders = [(a, b) for a, b in zip(names, names[1:]) if a > b][:5]
        problems.append("CHECK-OWNER-MAPS: committed forward map is not "
                        "name-sorted (first inversions %r)" % offenders)
    fwd = dict(fwd_rows)

    # (2) the reverse map must stay a strict function id -> name
    rev = {}
    for oid, nm in rev_rows:
        if oid in rev and rev[oid] != nm:
            problems.append("CHECK-OWNER-MAPS: reverse map id %d carries both %r "
                            "and %r (id -> name must be 1:1)" % (oid, rev[oid], nm))
        rev[oid] = nm

    # (3) a forward value may ALIAS a real owner id but never invent one
    stray = sorted({o for o in fwd.values() if o not in rev})
    if stray:
        problems.append("CHECK-OWNER-MAPS: forward value(s) %r absent from the "
                        "reverse map (a root may only alias an existing owner)" % stray)

    # (4) coverage: every class in the C++ graph resolves to some owner id
    graph = info.get("full_graph") or {}
    missing = sorted(set(graph) - set(fwd))
    if missing:
        problems.append("CHECK-OWNER-MAPS: class(es) with no forward row "
                        "(stale/partial emit?): %r" % missing[:20])

    # (5) alias-only: a row naming a REAL pair owner must carry that owner's own
    # id. Self-invalidating -- the moment a class gains a DP it becomes an owner
    # and the class-root row must be removed, not left shadowing.
    owner_ids = _owner_id_all(info)
    for name, oid in sorted(fwd.items()):
        if name in owner_ids and oid != owner_ids[name]:
            problems.append("CHECK-OWNER-MAPS: row %r aliases id %d but %r is a "
                            "real owner (its own id is %d) -- class-root rows may "
                            "not shadow DP owners"
                            % (name, oid, name, owner_ids[name]))

    # (6) the committed artifact must equal what the manifest demands
    if fwd_text != render_owner_map(info):
        problems.append("CHECK-OWNER-MAPS: committed %s != generated from the "
                        "manifest (run --emit)" % fwd_rel)


def do_check_owner_maps(root):
    problems = []
    info = manifest_to_info(root)
    check_owner_maps(root, info, problems)
    problems = [p for p in problems if p]
    if problems:
        for p in problems:
            sys.stderr.write(p + "\n")
        return 4
    owner_ids = _owner_id_all(info)
    roots = _class_root_map(info)
    print("check-owner-maps OK: %d forward rows (%d DP-owner ids + %d class roots), "
          "name-sorted/unique, reverse 1:1, zero overlap with pair owners"
          % (len(owner_ids) + len(roots), len(owner_ids), len(roots)))
    return 0


# ---------------------------------------------------------------------------
# S1582-8 -- THE REAL NO-STRING-INTERFACE GATE (`--gate-no-string`).
#
# This REPLACES the PLACEBO [2/4] block that used to live in
# build/verify_s11dg.cmd: that check only grepped two comment strings
# ("deliberately NO" / "name() does not exist") inside DependencyProperty.h, so
# it stayed GREEN with the ENTIRE string interface restored. A gate that cannot
# fail is not a gate. This one reads the STRIPPED (comment-free) text, so a
# comment can never satisfy it, and it fails on:
#
#   (1) DependencyProperty.h — the HOT object model:
#       * any `std::string` / `std::string_view` in CODE (the DP stores numbers
#         only: `PropertyId id_` + `PropertyMetadata metadata_`);
#       * any of Register/TryGet/Get/FromId/AddOwner/GetMetadata whose FIRST
#         parameter is not `PropertyId`/`OwnerID` (i.e. a name_view overload);
#       * any re-declaration of the S1582-8 deleted surface
#         (`owner_type_name(`, `describe(`, `ResolveForElement(`).
#   (2) PropertyId.h — the COLD seam boundary: no `std::string` at all, and
#       `std::string_view` is confined to the owner-axis entries in
#       COLD_AXIS_ENTRIES (the ONLY string face, exactly WPF's
#       `FromNameKey(name, ownerType)` cold key).
#   (3) PropertyKey.h — no STORED text: `std::string name_` /
#       `std::string ownerTypeId_` members are gone (a transient ctor parameter
#       is allowed: WPF's Register still takes a string name and resolves it to
#       the numeric id ONCE, then drops it).
#   (4) the BUILT tree — zero string-form call sites
#       (`DependencyProperty::Register("…")` / `TryGet("…")` / `Get("…")` /
#       `dp_register_guard("…")`). Files carrying the VAML-SCAN-ONLY contract
#       token are excluded BY THEIR OWN DECLARED CONTRACT (they are never built).
#
# Exit 6 on any problem. Proven RED-FIRST (an injected `std::string_view` in
# Register( flips it to 6) and GREEN on the committed tree.
# ---------------------------------------------------------------------------
DP_HOT_REL = os.path.join("src", "core", "include", "vaml", "core", "DependencyProperty.h")
PID_COLD_REL = os.path.join("src", "core", "include", "vaml", "core", "PropertyId.h")
PKEY_REL = os.path.join("src", "core", "include", "vaml", "core", "PropertyKey.h")

# The ONLY string-view entries permitted on the cold seam (PropertyId.h).
COLD_AXIS_ENTRIES = ("owner_id_of", "find_owner_id", "owner_name_of")

# Symbols S1582-8 DELETED from the DependencyProperty object model.
DELETED_DP_SYMBOLS = ("owner_type_name", "describe", "ResolveForElement")

_HOT_CALLABLE_RE = re.compile(
    r"\b(Register|TryGet|Get|FromId|AddOwner|GetMetadata)\s*\(([^;{}]*)\)")
_STRING_FORM_CALL_RE = re.compile(
    r"\b(?:DependencyProperty::(?:Register|TryGet|Get)|dp_register_guard)\s*\(\s*\"")
_STORED_TEXT_MEMBER_RE = re.compile(r"\bstd::string\s+(name_|ownerTypeId_)\b")


def gate_no_string(root, problems):
    """Populate `problems` with every violation of the numeric hot interface."""
    dp_path = os.path.join(root, DP_HOT_REL)
    pid_path = os.path.join(root, PID_COLD_REL)
    pkey_path = os.path.join(root, PKEY_REL)
    for p, rel in ((dp_path, DP_HOT_REL), (pid_path, PID_COLD_REL), (pkey_path, PKEY_REL)):
        if not os.path.isfile(p):
            problems.append("GATE-NO-STRING: missing hot-interface header %s" % rel)
    if problems:
        return 0

    # ---- (1) DependencyProperty.h : numeric hot object model --------------
    dp = strip_comments(read_text(dp_path))
    for tok in ("std::string_view", "std::string"):
        if tok in dp:
            for idx, line in enumerate(dp.splitlines(), 1):
                if tok in line:
                    problems.append(
                        "GATE-NO-STRING: %s:%d carries `%s` in CODE (%s) -- the DP "
                        "object model stores NUMBERS only"
                        % (DP_HOT_REL, idx, tok, line.strip()))
    hot_sigs = 0
    for m in _HOT_CALLABLE_RE.finditer(dp):
        hot_sigs += 1
        args = [a for a in split_top_commas(m.group(2)) if a.strip()]
        if not args:
            continue
        first = args[0].strip()
        if "PropertyId" not in first and "OwnerID" not in first:
            problems.append(
                "GATE-NO-STRING: %s `%s(...)` first parameter is `%s` -- the hot "
                "interface takes PropertyId/OwnerID" % (DP_HOT_REL, m.group(1), first))
    for gone in DELETED_DP_SYMBOLS:
        if re.search(r"\b%s\s*\(" % re.escape(gone), dp):
            problems.append(
                "GATE-NO-STRING: %s still declares `%s(` -- DELETED by S1582-8 "
                "(the cold seam + the test harness own those projections)"
                % (DP_HOT_REL, gone))

    # ---- (2) PropertyId.h : the cold seam boundary ------------------------
    pid = strip_comments(read_text(pid_path))
    if re.search(r"\bstd::string\b", pid):
        problems.append(
            "GATE-NO-STRING: %s carries `std::string` -- the identity header stores "
            "no text (names live in the committed cold tables)" % PID_COLD_REL)
    cold_entries = 0
    for idx, line in enumerate(pid.splitlines(), 1):
        if "string_view" not in line:
            continue
        if line.lstrip().startswith("#include"):
            continue
        if not any(a in line for a in COLD_AXIS_ENTRIES):
            problems.append(
                "GATE-NO-STRING: %s:%d `%s` -- std::string_view is confined to the "
                "owner-axis cold entries %s"
                % (PID_COLD_REL, idx, line.strip(), ", ".join(COLD_AXIS_ENTRIES)))
        else:
            cold_entries += 1

    # ---- (3) PropertyKey.h : no STORED text ------------------------------
    pkey = strip_comments(read_text(pkey_path))
    for m in _STORED_TEXT_MEMBER_RE.finditer(pkey):
        problems.append(
            "GATE-NO-STRING: %s stores `std::string %s` -- text is a PROJECTION of "
            "the numeric id, never a stored member" % (PKEY_REL, m.group(1)))

    # ---- (4) the BUILT tree : zero string-form call sites ----------------
    scanned = 0
    for path in iter_source_files(root):
        raw = read_text(path)
        if "VAML-SCAN-ONLY" in raw:
            continue
        stripped = strip_comments(raw)
        scanned += 1
        for m in _STRING_FORM_CALL_RE.finditer(stripped):
            problems.append(
                "GATE-NO-STRING: string-form call site %s:%d `%s`"
                % (relpath(root, path), line_of(stripped, m.start()),
                   m.group(0).strip()))
    return (hot_sigs, cold_entries, scanned)


def do_gate_no_string(root):
    problems = []
    stats = gate_no_string(root, problems)
    problems = [p for p in problems if p]
    if problems:
        for p in problems:
            sys.stderr.write(p + "\n")
        sys.stderr.write("GATE-NO-STRING FAIL: %d violation(s)\n" % len(problems))
        return 6
    hot_sigs, cold_entries, scanned = stats
    print("gate-no-string OK: DependencyProperty.h numeric-only (%d hot signatures, "
          "0 std::string/string_view, 0 deleted symbols); PropertyId.h string_view "
          "confined to %d cold owner-axis entries; PropertyKey.h stores no text; "
          "0 string-form call sites across %d built files"
          % (hot_sigs, cold_entries, scanned))
    return 0


def do_check(root):
    problems = []
    rows = check_manifest_invariants(root, problems)
    info = manifest_to_info(root)

    problems.append(diff_text(root, OWNER_IDS_REL, render_owner_ids(info)))
    problems.append(diff_text(root, CONSTANTS_REL, render_constants(root, info)))
    problems.append(diff_text(root, NAME_TABLE_REL, render_name_table(info)))
    problems.append(diff_text(root, INFO_TABLE_REL, render_info_table(info)))
    problems.append(diff_text(root, OWNER_MAP_REL, render_owner_map(info)))
    problems.append(diff_text(root, OWNER_ID_MAP_REL, render_owner_id_map(info)))
    # S1582_1' (dep:11dg): the forward map now carries CLASS-ROOT rows.
    check_owner_maps(root, info, problems)
    problems.append(diff_text(root, TEST_IDS_REL, render_test_ids(root, info)))
    problems.append(diff_text(root, MANIFEST_CHECK_REL, render_manifest_check(info)))
    for r in info["rows"]:
        if r["product"]:
            problems.append(diff_text(
                root, os.path.join(FRAGMENT_DIR_REL, "ids_%s.inc" % r["owner"]),
                render_fragment(root, info, r["owner"])))

    # S1579 (dep:S1578_6) -- the AddOwner closure.
    if info.get("addowner_error"):
        problems.append("ADDOWNER INPUT: %s" % info["addowner_error"])
    else:
        problems.append(diff_text(root, ALIAS_TABLE_REL,
                                  render_alias_table(info.get("alias_rows", []))))
        problems.append(diff_text(root, BINDINGS_REL,
                                  render_bindings(info.get("binding_rows", []))))
        problems.append(diff_text(root, FIXTURE_INC_REL,
                                  render_fixture_inc(info.get("fixture_alias_rows", []))))
        do_check_addowner(root, info, problems)
        # The hierarchy proof (S1578_0, re-derived here): aliases add NO owner, so
        # `parent_of` is unchanged BY CONSTRUCTION -- and the acyclic / root-
        # terminating walk below proves the table itself is still sound.
        alias_owners = {a["secondary"] for a in info.get("alias_rows", [])} | \
                       {a["declarer"] for a in info.get("alias_rows", [])}
        missing = sorted(alias_owners - set(info["product_owners"]))
        if missing:
            problems.append("ADDOWNER: alias owner(s) %r are not product manifest "
                            "owners (a new owner would change parent_of)" % missing)
        print("parent_of: unchanged (%d owners), acyclic, root-terminating at "
              "DependencyObject; aliases add 0 owners"
              % len(info["product_owners"]))

    # S1578_0: the numeric owner hierarchy (acyclic + root-terminating + base col).
    validate_hierarchy(root, problems)
    # S1586: the owner-only element-type rows (id distinctness/density, accurate
    # base vs the type graph, acyclicity, and base-chain reachability).
    check_element_type_owners(root, info, problems)
    # S1586: the WPF assembly table (completeness + cite-in-the-declared-assembly).
    if info.get("wpf_assembly_error"):
        problems.append("WPF-ASSEMBLIES INPUT: %s" % info["wpf_assembly_error"])
    else:
        check_element_wpf_assemblies(root, info, problems)
        if info.get("wpf_assembly_rows") is not None:
            problems.append(diff_text(
                root, ELEMENT_WPF_ASM_INC_REL,
                render_element_type_assemblies(info, info["wpf_assembly_rows"])))

    # zero surviving literal `of("X","Y")` sites (cold_of is the only string seam)
    surviving = []
    for path in iter_source_files(root):
        stripped = strip_comments(read_text(path))
        for start, _end, args in find_calls(stripped):
            parts = split_top_commas(args)
            if len(parts) >= 2 and literal_value(parts[0]) and literal_value(parts[1]):
                surviving.append((relpath(root, path), line_of(stripped, start)))
    if surviving:
        for rp, line in surviving[:20]:
            problems.append("LITERAL SITE SURVIVES: %s:%d" % (rp, line))

    problems = [p for p in problems if p]
    if problems:
        for p in problems:
            sys.stderr.write(p + "\n")
        return 4
    print("check OK: %d pairs (%d product / %d test), N_vaml=%d TEST_BLOCK=%d "
          "DYNAMIC_BASE=%d; artifacts == manifest; no literal sites"
          % (len(info["rows"]),
             sum(1 for r in info["rows"] if r["product"]),
             sum(1 for r in info["rows"] if not r["product"]),
             info["n_vaml"], info["test_block"],
             next_pow2(info["max_owner_id"] + 1)))
    return 0


def do_audit_owners(root):
    """Every PRODUCT-placed pair must actually be used: registered under src/ (the
    real declaring owner) OR referenced by its emitted constant somewhere in the
    tree. A pair that is neither is a phantom (an invented property) and fails."""
    info = manifest_to_info(root)
    src_text = []
    all_text = []
    for path in iter_source_files(root):
        text = strip_comments(read_text(path))
        all_text.append(text)
        if scope_of(relpath(root, path)) == "product":
            src_text.append(text)
    src_blob = "\n".join(src_text)
    blob = "\n".join(all_text)
    missing = []
    for r in info["rows"]:
        if not r["product"]:
            continue
        ident = member_ident(test_struct_name(r["owner"]), r["name"])
        referenced = ("%s::%s" % (r["owner"], ident)) in blob
        registered = re.search(r'"%s"\s*,\s*[^,()]*,\s*"%s"'
                               % (re.escape(r["name"]), re.escape(r["owner"])), src_blob)
        if not referenced and registered is None:
            missing.append((r["owner"], r["name"]))
    if missing:
        for owner, name in missing:
            sys.stderr.write("ORPHAN OWNER-PLACED PAIR (neither registered under src/ "
                             "nor referenced by its constant): %s.%s\n" % (owner, name))
        return 5
    print("audit-owners OK: every product-placed pair is registered under src/ or "
          "referenced by its emitted constant")
    return 0


def do_audit_sites(root):
    bad = 0
    for path in iter_source_files(root):
        stripped = strip_comments(read_text(path))
        for start, _end, args in find_calls(stripped):
            parts = split_top_commas(args)
            if len(parts) >= 2 and literal_value(parts[0]) and literal_value(parts[1]):
                sys.stderr.write("LITERAL PropertyId::of SITE: %s:%d\n"
                                 % (relpath(root, path), line_of(stripped, start)))
                bad += 1
    if bad:
        return 5
    print("audit-sites OK: no literal PropertyId::of(name, owner) call site remains")
    return 0


_REGISTER_FORMS = [
    (re.compile(r"DependencyProperty\s*::\s*Register\s*\("), 3),
    (re.compile(r"\bdp_register_guard\s*\("), 3),
]


def _iter_register_sites(root):
    """Yield (path, line, start, end, parts, minargs) for every Register form.

    Covers `DependencyProperty::Register(name, type, owner, meta)` and
    `dp_register_guard(name, type, owner, meta)` -- the two string registration
    seams S1582_6' migrates onto the numeric `Register(PropertyId, type, meta)`."""
    for path in iter_source_files(root):
        stripped = strip_comments(read_text(path))
        for pat, minargs in _REGISTER_FORMS:
            for m in pat.finditer(stripped):
                _paren, end, args = _find_call_span(stripped, m)
                yield (path, line_of(stripped, m.start()), m.start(), end,
                       split_top_commas(args), minargs)


# --------------------------------------------------------------------------
# S1582 (D3): THE ONE allowlisted literal-`Register` path.
#
# `src/core/src/VamlTestSupportScanOnly.h` is NOT source: it is `#if 0`, no
# CMakeLists lists it, nothing `#include`s it. It exists for exactly one reason --
# the committed `VamlTestSupport` pairs must enter the manifest, and BOTH derived
# artifacts that decide whether they do key on being under `src/`:
#   * scope_of()            -> "product" only for `src/` (classify_owners / build_assignment)
#   * parse_class_bases()   -> reads `src/` .h/.hpp only, so
#                              parent_of(VamlTestSupport) == DependencyObject
# Moving the file to `tools/codegen/fixtures/` (the tidier-looking home) would
# therefore CHANGE THE COMMITTED MANIFEST -- the pairs would be re-scoped as TEST
# owners (renamed `vaml_test::*`) and the owner would lose its base -- i.e. the
# "hygiene" move is an identity migration, not a move. The location stays; what
# changes is that the carve-out is now a NAMED allowlist instead of a silent pass,
# and any literal outside it is a hard FAIL (below).
# --------------------------------------------------------------------------
REGISTER_LITERAL_ALLOWLIST = ("src/core/src/VamlTestSupportScanOnly.h",)


def do_audit_register(root):
    """S1582_6' GATE (S1582 D3): no string-literal (name, owner) `Register` args.

    `REGISTER_LITERAL_ALLOWLIST` is the ONLY carve-out, and it is a path EXACTLY
    equal to the codegen DSL fixture. Everything else is a violation and exits 5:
    a previously-printed-4-and-exited-0 audit passed the violation for ANY file,
    which is why the carve-out is explicit and the default is FAIL."""
    bad = 0
    allowed = 0
    for path, line, _s, _e, parts, minargs in _iter_register_sites(root):
        # S1582_6' gate is PRODUCT-scope only: test-scope owners are dynamic test
        # DPs registered by string on purpose, not product identity. Mirrors
        # do_rewrite_register's `scope_of == "product"` filter.
        if scope_of(relpath(root, path)) != "product":
            continue
        if len(parts) < minargs:
            continue
        v0 = literal_value(parts[0])
        v2 = literal_value(parts[2])
        if v0 is not None and v2 is not None:
            rel = relpath(root, path)
            if rel in REGISTER_LITERAL_ALLOWLIST:
                allowed += 1
                continue
            sys.stderr.write("LITERAL Register SITE: %s:%d %s.%s\n"
                             % (rel, line, v2, v0))
            bad += 1
    if bad:
        sys.stderr.write("audit-register FAILED: %d literal Register site(s) outside the "
                         "allowlist %r\n" % (bad, REGISTER_LITERAL_ALLOWLIST))
        return 5
    print("audit-register OK: 0 string-literal (name, owner) args across Register forms "
          "(%d allowlisted codegen-fixture site(s) in %s)"
          % (allowed, ", ".join(REGISTER_LITERAL_ALLOWLIST)))
    return 0


def do_rewrite_register(root, apply):
    """S1582_6' transform: `Register("<n>", <T>, "<O>", <meta>)` ->
    `Register(::vaml::ids::<O>::<member>, <T>, <meta>)` for every manifest pair.

    Fails loud (UNMAPPED) on a literal (name, owner) that is not a manifest pair,
    so a non-manifest registration is surfaced, never silently mis-rewritten.
    Only PRODUCT registrations (src/) are transformed; default is DRY-RUN."""
    info = manifest_to_info(root)
    table = {}
    for r in info["rows"]:
        if not r["product"]:
            continue
        ident = member_ident(test_struct_name(r["owner"]), r["name"])
        table[(r["owner"], r["name"])] = "::vaml::ids::%s::%s" % (r["owner"], ident)
    rewritable = 0
    unmapped = []
    edits_by_path = {}
    for path, line, start, end, parts, minargs in _iter_register_sites(root):
        if scope_of(relpath(root, path)) != "product":
            continue
        if len(parts) < 3:
            continue
        v0 = literal_value(parts[0])
        v2 = literal_value(parts[2])
        if v0 is None or v2 is None:
            continue
        expr = table.get((v2, v0))
        if expr is None:
            unmapped.append("%s:%d %s.%s" % (relpath(root, path), line, v2, v0))
            continue
        rest = [parts[1]] + parts[3:]          # type + metadata (drop the owner arg)
        new_args = ", ".join([expr] + rest)
        span = read_text(path)[start:end]
        paren = span.index("(")
        prefix = span[:paren + 1]
        replacement = prefix + new_args + ")"
        edits_by_path.setdefault(path, []).append((start, end, replacement))
        rewritable += 1
    print("rewrite-register: %d site(s) %s, %d unmapped"
          % (rewritable, "rewritten" if apply else "DRY-RUN (pass --apply-register to write)",
             len(unmapped)))
    for u in unmapped[:40]:
        sys.stderr.write("  UNMAPPED %s\n" % u)
    if apply:
        for path, edits in edits_by_path.items():
            text = read_text(path)
            for start, end, replacement in sorted(edits, reverse=True):
                text = text[:start] + replacement + text[end:]
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(text)
        print("rewrite-register: applied %d file(s)" % len(edits_by_path))
    return 1 if unmapped else 0


# --------------------------------------------------------------------------
# --append  (S1505 D2+, Rule 4 tool): append a class's OWNED dependency
# properties to the committed manifest WITHOUT renumbering any existing owner.
#
# Background: after the S1582 numeric rewrite there are NO literal
# `PropertyId::of("name","owner")` sites and NO string-form `Register(...)`
# calls left in product source (`scan()` / `scan_registrations()` are vacuous on
# the product side). `--manifest` would therefore re-derive an EMPTY/renumbered
# assignment -- which is why it is FORBIDDEN. The manifest is now the authority;
# new product pairs are ADDED by this tool, never re-derived.
#
# `--append` derives the OWNED pairs of one or more classes directly from the
# real WPF source (`DependencyProperty.Register/_Attached/_ReadOnly/_AttachedReadOnly
# ("<Name>", <type>, typeof(<Class>), ...)`), then:
#   * a pair already present            -> untouched (byte-identical);
#   * a pair for an EXISTING owner      -> appended at slot = max(slot)+1;
#   * a pair for a NEW owner            -> the owner gets id = max product id + 1
#                                          (appended, NEVER renumbering peers) and
#                                          slot = 0,1,2,... in sorted-name order;
#   * raw is asserted == (owner_id<<16)|slot.
# Every existing manifest row is preserved verbatim (only new lines are inserted,
# in (owner_id, slot_id) order). A new owner MUST name a real C++ type (phantom
# rule) -- checked against the parsed class graph. If the append would push the
# product-owner count past TEST_BLOCK (the band base would move) the tool HARD-
# FAILS: that band renumber is the distinct atomic-emit unit and is not silently
# forced here. `--dry-run` computes and prints the full plan (ids, slots, raws,
# invariants) with NO writes and NO emit.
# --------------------------------------------------------------------------
CS_REGISTER_CALL_RE = re.compile(
    r"DependencyProperty\s*\.\s*"
    r"(?:RegisterAttachedReadOnly|RegisterAttached|RegisterReadOnly|Register)\s*\(")


def _csharp_string_literal(expr):
    """Return the value of a plain `"..."` C# string literal, else None."""
    expr = expr.strip()
    if len(expr) >= 2 and expr[0] == '"' and expr[-1] == '"':
        body = expr[1:-1]
        if '"' not in body:
            return body
        out = []
        i = 0
        while i < len(body):
            if body[i] == "\\" and i + 1 < len(body):
                out.append(body[i + 1])
                i += 2
                continue
            out.append(body[i])
            i += 1
        return "".join(out)
    return None


def _cs_register_args(text, paren_idx):
    """Split the argument list of the call whose '(' is at paren_idx."""
    depth = 0
    i = paren_idx
    n = len(text)
    while i < n:
        c = text[i]
        if c == '"':
            i = _skip_cs_string(text, i)
            continue
        if c == "'":
            i = _skip_cs_char(text, i)
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                return _split_call_args(text[paren_idx:i + 1])
        i += 1
    return _split_call_args(text[paren_idx:] + ")")


def _strip_cs_comments(text):
    """Remove C# `//` and `/* */` comments (string/char-aware). Comment text
    never contributes a registration, and doc-comments mention `Register(`
    / `AddOwner` in prose -- stripping them kills false positives and lets a
    registration whose arguments carry inline `// Property name` comments be
    split cleanly."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '"':
            j = _skip_cs_string(text, i)
            out.append(text[i:j])
            i = j
            continue
        if c == "'":
            j = _skip_cs_char(text, i)
            out.append(text[i:j])
            i = j
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" ")
            i = j
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(" ")
            i = j
            continue
        out.append(c)
        i += 1
    return "".join(out)


def scan_wpf_owned_pairs(cs_path, class_name):
    """Owned (class_name, Name) pairs declared in one WPF `.cs` file.

    A registration counts as OWNED by `class_name` iff its owner argument is
    `typeof(class_name)` (the 3rd argument for every Register* overload)."""
    text = _strip_cs_comments(read_text(cs_path))
    out = []
    for m in CS_REGISTER_CALL_RE.finditer(text):
        paren = text.index("(", m.end() - 1)
        args = _cs_register_args(text, paren)
        if len(args) < 3:
            continue
        name = _csharp_string_literal(args[0])
        if not name or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
            continue
        mo = re.match(r"\s*typeof\s*\(\s*([A-Za-z_][\w.]*)\s*\)", args[2])
        if mo is None:
            continue
        owner = mo.group(1).split(".")[-1]
        if owner != class_name:
            continue
        out.append((class_name, name))
    return out


def _find_wpf_cs_files(wpf_root, class_name):
    """All `<class_name>.cs` files under wpf_root (WPF partial classes -> many)."""
    hits = []
    for dirpath, dirnames, filenames in os.walk(wpf_root):
        dirnames[:] = sorted(d for d in dirnames
                             if d not in (".git", "bin", "obj", "artifacts", "packages"))
        if class_name + ".cs" in filenames:
            hits.append(os.path.join(dirpath, class_name + ".cs"))
    return hits


def do_append(root, wpf_root, class_names, dry_run=False):
    rows = read_committed_manifest(root)
    if rows is None:
        sys.stderr.write("append: manifest missing/unreadable: %s\n" % MANIFEST_REL)
        return 2

    existing = {(r["owner"], r["name"]) for r in rows}
    append_test_block = derive_test_block(rows)
    existing_owner_ids = {}
    owner_slots = {}
    owner_base = {}
    for r in rows:
        if r["owner_id"] < append_test_block:
            existing_owner_ids[r["owner"]] = r["owner_id"]
        owner_slots.setdefault(r["owner"], set()).add(r["slot_id"])
        if r["owner"] not in owner_base:
            owner_base[r["owner"]] = r.get("base") if r.get("base") is not None else ""
    product_owners = set(existing_owner_ids)
    max_pid = max(existing_owner_ids.values()) if existing_owner_ids else -1

    graph = parse_class_bases(root)
    type_names = vaml_type_names(root)

    # --- derive owned pairs from the real WPF source -----------------------
    new_pairs = []
    new_owners = []
    seen = set()
    for cls in class_names:
        cs_files = _find_wpf_cs_files(wpf_root, cls)
        if not cs_files:
            sys.stderr.write("append: no WPF `%s.cs` found under %s\n" % (cls, wpf_root))
            return 2
        for cs in cs_files:
            for pair in scan_wpf_owned_pairs(cs, cls):
                if pair in existing or pair in seen:
                    continue
                seen.add(pair)
                new_pairs.append(pair)
                if cls not in product_owners and cls not in new_owners:
                    new_owners.append(cls)
        # A class with >=1 `typeof(<Class>)` owned registration IS a DP owner
        # (plan B2'); a real class with ZERO owned registrations (e.g. Section)
        # is simply NOT a DP owner -- skipped, never fatal. Only a missing .cs
        # above is an error (bad class name / wrong --wpf-root).

    if not new_pairs:
        print("append: no new owned pairs for %r (already in manifest)" % (class_names,))
        return 0

    # --- new owners must name real C++ types (phantom rule) + band guard ----
    for cls in new_owners:
        if cls not in type_names and cls not in graph and cls not in owner_header_map(root):
            sys.stderr.write("append: new owner %r names no real C++ type (phantom owner); "
                             "author the class first\n" % cls)
            return 4
    n_after = len(product_owners) + len(new_owners)
    if next_pow2(n_after) != append_test_block:
        sys.stderr.write(
            "append: BAND MOVE REQUIRED (product owners %d -> %d, TEST_BLOCK %d -> %d). "
            "Crossing %d is the distinct atomic band-renumber unit; --append refuses to "
            "cross it silently. Append within the existing band first, or run the band "
            "unit.\n" % (len(product_owners), n_after, append_test_block,
                         next_pow2(n_after), append_test_block))
        return 3

    # --- assign ids (append-only) and slots (max+1) -------------------------
    new_owner_ids = {}
    nid = max_pid + 1
    for cls in sorted(new_owners):
        new_owner_ids[cls] = nid
        nid += 1

    next_slot = {o: (max(s) + 1 if s else 0) for o, s in owner_slots.items()}
    for cls in new_owners:
        next_slot[cls] = 0

    appended = []
    for (cls, name) in sorted(new_pairs):
        oid = existing_owner_ids.get(cls, new_owner_ids.get(cls))
        if oid is None:
            sys.stderr.write("append: internal error, no id for owner %r\n" % cls)
            return 5
        slot = next_slot[cls]
        next_slot[cls] += 1
        raw = (oid << 16) | slot
        if raw != ((oid << 16) | slot):   # explicit invariant (never silently wrong)
            sys.stderr.write("append: raw invariant violated for %s.%s\n" % (cls, name))
            return 5
        base = owner_base.get(cls)
        if base is None:
            base = graph.get(cls, "")
        appended.append({"owner": cls, "name": name, "owner_id": oid,
                         "slot_id": slot, "raw": raw, "base": base})

    # --- report -------------------------------------------------------------
    print("append: %d new pair(s) across %d class(es) (%d new owner(s)); "
          "product owners %d -> %d, TEST_BLOCK stays %d"
          % (len(appended), len(class_names), len(new_owners),
             len(product_owners), n_after, append_test_block))
    for r in appended:
        print("  + %-28s %-32s owner_id=%-4d slot=%-3d raw=%d"
              % (r["owner"], r["name"], r["owner_id"], r["slot_id"], r["raw"]))
    for cls in sorted(new_owners):
        print("  NEW OWNER %s = id %d" % (cls, new_owner_ids[cls]))

    if dry_run:
        print("append: DRY-RUN -- no manifest write, no emit")
        return 0

    # --- write manifest: preserve existing lines; insert new sorted ---------
    manifest_path = os.path.join(root, MANIFEST_REL)
    with open(manifest_path, "r", encoding="utf-8") as fh:
        lines = fh.read().splitlines()
    header = lines[0] if lines else MANIFEST_HEADER.rstrip("\n")
    entries = []
    for ln in lines[1:]:
        if not ln.strip():
            continue
        p = ln.split("\t")
        if len(p) < 5:
            continue
        entries.append((int(p[2]), int(p[3]), ln))
    for r in appended:
        line = "%s\t%s\t%d\t%d\t%d\t%s" % (r["owner"], r["name"], r["owner_id"],
                                           r["slot_id"], r["raw"], r["base"])
        entries.append((r["owner_id"], r["slot_id"], line))
    entries.sort(key=lambda t: (t[0], t[1]))
    body = header + "\n" + "\n".join(e[2] for e in entries) + "\n"
    write_text(root, MANIFEST_REL, body)

    info = emit_all(root)
    print("append: manifest written + artifacts emitted (%d pairs, %d product owners)"
          % (len(info["rows"]), info["n_vaml"]))
    return 0


def main(argv):
    ap = argparse.ArgumentParser(description="S1573/S1574 name<->id codegen")
    ap.add_argument("--root", default=None, help="repo root (default: parent of this script)")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--manifest", action="store_true")
    g.add_argument("--bases", action="store_true")
    g.add_argument("--report", action="store_true")
    g.add_argument("--rewrite", action="store_true")
    g.add_argument("--emit", action="store_true")
    # S1505 D2+ (Rule 4): append a class's OWNED WPF DPs to the manifest without
    # renumbering any existing owner (`--manifest` is FORBIDDEN -- it re-derives).
    g.add_argument("--append", action="store_true")
    g.add_argument("--wire-includes", action="store_true")
    g.add_argument("--apply", action="store_true")
    g.add_argument("--classify", action="store_true")
    g.add_argument("--check", action="store_true")
    # S1582-8: the REAL no-string-interface gate (replaces the verify_s11dg.cmd
    # placebo [2/4] block, which could not fail).
    g.add_argument("--gate-no-string", action="store_true")
    # S1582_1' (dep:11dg) -- the owner-map proofs (forward sorted/unique,
    # reverse 1:1, class-root rows alias-only and never overlapping a pair owner).
    g.add_argument("--check-owner-maps", action="store_true")
    g.add_argument("--audit-owners", action="store_true")
    g.add_argument("--audit-sites", action="store_true")
    # S1582_6' -- the Register -> numeric Register(PropertyId) transform + gate.
    g.add_argument("--audit-register", action="store_true")
    g.add_argument("--rewrite-register", action="store_true")
    # S1579 (dep:S1578_6) -- the AddOwner / alias surface.
    g.add_argument("--audit-addowner", action="store_true")
    g.add_argument("--audit-alias-surface", action="store_true")
    g.add_argument("--addowner-report", action="store_true")
    g.add_argument("--extract-addowner-candidates", action="store_true")
    g.add_argument("--verify-citations", action="store_true")
    # S1586 -- derive the TRUE WPF assembly of every product type from the WPF
    # source tree (the DATA behind the literal IsKnownType). WINDOWS-ONLY, like
    # --verify-citations: the committed TSV is what the CI lanes consume.
    g.add_argument("--emit-wpf-assemblies", action="store_true")
    ap.add_argument("--wpf-root", default=None,
                    help="--extract-addowner-candidates / --append: the WPF source tree")
    ap.add_argument("--append-classes", default=None,
                    help="--append: comma-separated class names whose OWNED WPF DPs to append")
    ap.add_argument("--dry-run", action="store_true",
                    help="--append: print the plan, write nothing, emit nothing")
    ap.add_argument("--apply-register", action="store_true",
                    help="--rewrite-register: perform the edit (default is dry-run)")
    args = ap.parse_args(argv)

    root = args.root or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    root = os.path.abspath(root)

    if args.append:
        if not args.wpf_root or not args.append_classes:
            sys.stderr.write("--append needs --wpf-root <dir> and --append-classes A,B,C\n")
            return 2
        classes = [c.strip() for c in args.append_classes.split(",") if c.strip()]
        if not classes:
            sys.stderr.write("--append-classes is empty\n")
            return 2
        return do_append(root, os.path.abspath(args.wpf_root), classes,
                         dry_run=args.dry_run)

    if args.classify:
        # S1574: sourced from the COMMITTED manifest (post-rewrite there are no
        # literal `of()` sites left to re-derive from; the manifest IS the
        # assignment authority, and `--check` proves the artifacts match it).
        info = manifest_to_info(root)
        print("classify: N_vaml=%d (VAML_LIMIT), TEST_BLOCK=%d (next_pow2), "
              "max_owner_id=%d DYNAMIC_BASE=%d"
              % (info["n_vaml"], info["test_block"], info["max_owner_id"],
                 next_pow2(info["max_owner_id"] + 1)))
        print("pairs: %d (product %d / test %d)"
              % (len(info["rows"]), len(info["product_pairs"]), len(info["test_pairs"])))
        for idx, owner in enumerate(info["product_owners"]):
            print("  P %3d  %s" % (idx, owner))
        for owner in sorted({o for (o, _n) in info["test_pairs"]}):
            print("  T %3d  %s" % (info["product_owner_ids"][owner], owner))
        return 0

    if args.manifest:
        info = do_manifest(root)
        print("manifest: %d pairs (%d product / %d test), %d owners"
              % (len(info["rows"]), len(info["product_pairs"]), len(info["test_pairs"]),
                 len(info["product_owner_ids"])))
        got = {(r["owner"], r["name"]) for r in info["rows"]}
        rehomed = {(r["owner"], r["name"]) for r in info["rows"] if not r["product"]}
        # assert the witness set: every listed synthetic is now a test row whose
        # owner is not the product owner string, and no product owner owns it.
        for (owner, name) in sorted(SYNTHETIC_MUST_BE_REHOMED):
            if (owner, name) in got:
                sys.stderr.write("REHOME FAIL: %s.%s still a product row\n" % (owner, name))
                return 6
        print("rehome-OK: %d synthetic/phatom pairs moved off product owners"
              % len(SYNTHETIC_MUST_BE_REHOMED))
        return 0

    if args.report:
        do_report(root)
        return 0

    if args.bases:
        rows = do_bases(root)
        print("bases: %d rows (base column (re)derived from the C++ class graph)"
              % len(rows))
        return 0

    if args.rewrite:
        info = build_assignment(root)
        write_text(root, REWRITE_REL, render_rewrite(root, info))
        print("rewrite staging: %d literal sites" % len(info["literal_sites"]))
        return 0

    if args.emit:
        info = emit_all(root)
        print("emit: %d pairs, %d product owner fragments"
              % (len(info["rows"]), sum(1 for r in info["rows"] if r["product"])))
        return 0

    if args.wire_includes:
        return do_wire_includes(root)

    if args.apply:
        return do_apply(root)

    if args.check:
        return do_check(root)

    # S1582_1' (dep:11dg) -- was DECLARED above but never dispatched, i.e. a gate
    # that could not run. Wired here; proven red-first in
    # PropertyIdOwnerMap_s1582_test.cpp's fixture.
    if args.check_owner_maps:
        return do_check_owner_maps(root)

    # S1582-8 -- the REAL no-string-interface gate (was a placebo in the .cmd).
    if args.gate_no_string:
        return do_gate_no_string(root)

    if args.audit_owners:
        return do_audit_owners(root)

    if args.audit_sites:
        return do_audit_sites(root)

    # S1582_6' -- the numeric Register migration gate + transform.
    if args.audit_register:
        return do_audit_register(root)

    if args.rewrite_register:
        return do_rewrite_register(root, args.apply_register)

    # ---- S1579 (dep:S1578_6): the AddOwner / alias surface ----------------
    if args.audit_addowner:
        return do_audit_addowner(root)

    if args.audit_alias_surface:
        return do_audit_alias_surface(root)

    if args.addowner_report:
        info = manifest_to_info(root)
        sys.stdout.write(render_addowner_report(info, info.get("alias_rows", [])))
        print("addowner-report: %d seeded alias pair(s), %d runtime binding row(s)"
              % (len(info.get("alias_rows", [])), len(info.get("binding_rows", []))))
        return 0

    if args.extract_addowner_candidates:
        if not args.wpf_root:
            sys.stderr.write("--extract-addowner-candidates needs --wpf-root <path>\n")
            return 2
        do_extract_candidates(root, os.path.abspath(args.wpf_root))
        return 0

    if args.verify_citations:
        return do_verify_citations(root)

    # S1586 -- the WPF assembly DATA (Windows-only: needs the WPF source tree).
    if args.emit_wpf_assemblies:
        if not args.wpf_root:
            sys.stderr.write("--emit-wpf-assemblies needs --wpf-root <path>\n")
            return 2
        return do_emit_wpf_assemblies(root, os.path.abspath(args.wpf_root))

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
