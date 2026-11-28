#!/usr/bin/env python3
"""S1578_1 (D1b-1) one-shot call-site rewriter.

Wraps the OWNER argument of every identity-seam call in `::vaml::owner_id_of(...)`
(the sanctioned string->OwnerID boundary), unless the owner argument is already
an OwnerID-typed expression. This lands the owner axis as NUMERIC (OwnerID) across
src/ + test/ with a single mechanical pass, reusing the tool's C-literal-aware
scanner.

TARGETED FUNCTIONS (owner is argument index 1, a 2-argument call):
  * PropertyId::cold_of / cold_of
  * PropertyId::find
  * .id_of / id_of
  * .try_id / try_id
  * .try_find / try_find   (2-arg registry form only; the 1-arg EnumDomain form
                            is skipped)

LEFT UNTOUCHED: declarations/definitions (the owner arg is a TYPE there, e.g.
`OwnerID owner` / `std::string_view owner`), anything already OwnerID-typed, and
non-seam `find` calls (container / std::string::find — handled manually).
"""

from __future__ import annotations
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import property_id_gen as g  # reuse scanner primitives

FUNCS = [
    (re.compile(r"(?<![A-Za-z0-9_])cold_of\s*\("), "two"),
    (re.compile(r"PropertyId\s*::\s*find\s*\("), "two"),
    (re.compile(r"(?<![A-Za-z0-9_])id_of\s*\("), "two"),
    (re.compile(r"(?<![A-Za-z0-9_])try_id\s*\("), "two"),
    (re.compile(r"(?<![A-Za-z0-9_])try_find\s*\("), "two"),
    # Registry `.find(name, "<literal owner>")` — the 2-arg form whose owner is a
    # string LITERAL. (std::string::find's 2nd arg is an integer position and
    # unordered_map::find is 1-arg, so a literal 2nd arg is unambiguously a
    # registry owner.)
    (re.compile(r"(?:\.|->)\s*find\s*\("), "findlit"),
]

# Owner-argument expressions that are ALREADY OwnerID-typed (or type decls).
_OWNER_ID_HINTS = (
    "::vaml::owner_id_of(", "owner_id_of(", "OwnerIDS::", "::vaml::OwnerIDS::",
    "OwnerID{", "OwnerID ", "std::string_view", "owner_type_id(",
    "->owner()", ".owner() ", "TOwner",
)


def looks_like_owner_id(expr: str) -> bool:
    e = expr.strip()
    if e.startswith("*"):  # *optional<OwnerID>
        return True
    for h in _OWNER_ID_HINTS:
        if e.startswith(h) or h in e:
            return True
    return False


def top_level_comma_span(args: str):
    """Return (idx0, idx1) of the FIRST top-level comma, or None."""
    depth = 0
    i = 0
    n = len(args)
    while i < n:
        c = args[i]
        if c == '"':
            i = g.scan_string(args, i)
            continue
        if c == "'":
            i = g.scan_char(args, i)
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            return i
        i += 1
    return None


def rewrite_file(text: str):
    stripped = g.strip_comments(text)
    spans = []  # (paren_idx, end_idx, kind)
    for pat, kind in FUNCS:
        for m in pat.finditer(stripped):
            paren, end, _args = g._find_call_span(stripped, m)
            spans.append((paren, end, kind))
    # de-dup + right-to-left
    seen = set()
    uniq = []
    for paren, end, kind in spans:
        if (paren, end) in seen:
            continue
        seen.add((paren, end))
        uniq.append((paren, end, kind))
    uniq.sort(reverse=True)
    out = text
    changed = 0
    for paren, end, kind in uniq:
        args = out[paren + 1:end - 1]
        first = top_level_comma_span(args)
        if first is None:
            continue
        rest = args[first + 1:]
        if top_level_comma_span(rest) is not None:
            continue
        owner = rest
        if kind == "findlit" and not owner.strip().startswith('"'):
            continue  # only a literal-owner registry find is a seam
        if looks_like_owner_id(owner):
            continue
        if owner.strip() == "":
            continue
        new_args = args[:first + 1] + " ::vaml::owner_id_of(" + owner.strip() + ")"
        out = out[:paren + 1] + new_args + out[end - 1:]
        changed += 1
    return out, changed


def _iter_all(root):
    skip = {"build", ".git", "third_party", "docs", "node_modules", ".continueVS",
            "wpf"}
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in skip]
        for fn in filenames:
            if fn.endswith((".h", ".hpp", ".cpp", ".inl", ".cc", ".cxx")):
                yield os.path.join(dirpath, fn)


def main(root):
    total = 0
    files = 0
    for path in _iter_all(root):
        text = g.read_text(path)
        new, n = rewrite_file(text)
        if n:
            with open(path, "w", encoding="utf-8", newline="") as fh:
                fh.write(new)
            total += n
            files += 1
    print("rewrote %d owner-argument sites across %d files" % (total, files))


if __name__ == "__main__":
    r = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    main(os.path.abspath(r))
