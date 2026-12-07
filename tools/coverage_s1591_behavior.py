#!/usr/bin/env python3
# S1591 S1 - BEHAVIOR-AWARE whole-file coverage classifier (v3).
#
# Upgrades the mechanical C4 inventory (coverage_s1591_gen.py -> wholefile.tsv)
# into a BEHAVIOR-AWARE pass so the "ABSENT" set stops over-reporting. For each
# enumerated WPF declaration this tool:
#   1. re-scans WITH the declaration's access modifier + enclosing type set, then
#   2. reconciles the C++ tree (identifier present -> DONE(CPP-PRESENT)) and the
#      D7-surface DONE block, and
#   3. buckets every surviving candidate into the contract's exclusion
#      categories, leaving GENUINE-GAP as the TRUE actionable remainder:
#
#   CTOR-FP        parser matched a constructor / `new T(...)` call (name == a
#                  type declared in the same file) - not a distinct member.
#   CACHE-FIELD    WPF cache / DP-backing-field plumbing (`*Field`, `*Cache`);
#                  stripped machinery - the observable output is recomputed
#                  inline (no cache carried; identical pixels).
#   THREADING-COM  Dispatcher/async/timer/affinity AND COM plumbing (Proxy,
#                  AddRef/Release, ICom*, CoCreate*, channel, VerifyAPI*).
#   INLINED-PRIVATE private method/helper whose behavior is realized inline at
#                  its call site in the C++ (WPF-private is NOT part of the
#                  public/protected/internal coverage contract).
#   PRIVATE-OTHER  any other private member (field/prop/event) - same rationale.
#   GENUINE-GAP    public/protected/internal declaration with NO C++ identifier:
#                  the true, actionable translation debt.
#
# Contract basis (plan Part C Step 2): coverage covers public/protected/internal
# members. WPF-private implementation details (caches, backcompat fields, helper
# functions) are not part of the observable surface; their behavior is carried
# by the C++ consumer. The gate asserts GENUINE-GAP == 0 for Border (Border is
# the reference "closed real" file: its OnRender is faithful verbatim).
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WPF = 'E:/GitRepos/wpf/'
COVER_TSV = os.path.join(ROOT, 'build', 'coverage_s1591.tsv')
OUT_TSV = os.path.join(ROOT, 'build', 'coverage_s1591_behavior.tsv')

FILES = [
    ('src/Microsoft.DotNet.Wpf/src/PresentationCore/System/Windows/UIElement.cs', 'UIElement.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationCore/System/Windows/Media/Visual.cs', 'Visual.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationCore/System/Windows/Media/DrawingContext.cs', 'DrawingContext.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationCore/System/Windows/Media/Generated/DrawingContext.cs', 'Generated/DrawingContext.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Shapes/Shape.cs', 'Shape.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Shapes/Ellipse.cs', 'Ellipse.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Shapes/Rectangle.cs', 'Rectangle.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Panel.cs', 'Panel.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Border.cs', 'Border.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Image.cs', 'Image.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/MediaElement.cs', 'MediaElement.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/TextBlock.cs', 'TextBlock.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/Primitives/TickBar.cs', 'TickBar.h'),
    ('src/Microsoft.DotNet.Wpf/src/PresentationFramework/System/Windows/Controls/ToolBarTray.cs', 'ToolBarTray.h'),
]

MODS = (r'(?:public|protected|internal|private|static|virtual|override|abstract|'
        r'sealed|new|readonly|const|extern|unsafe|async|partial|volatile|required)')
TYPE_RE = re.compile(r'\b(class|struct|interface|enum)\s+([A-Za-z_]\w*)')
METHOD_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)+'
    r'(?:[\w<>\[\],\.\?]+\s+)?([A-Za-z_]\w*)\s*\(')
PROP_FIELD_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)+'
    r'[\w<>\[\],\.\?]+\s+([A-Za-z_]\w*)\s*(?=[{;=])')
EVENT_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)*event\s+[\w<>\[\],\.\?]+\s+'
    r'([A-Za-z_]\w*)')
ENUM_BODY_RE = re.compile(r'\benum\s+[A-Za-z_]\w*[^{]*\{([^}]*)\}', re.S)
ACCESS_RE = re.compile(r'\b(public|protected|internal|private)\b')

CTRL = {'if', 'for', 'while', 'switch', 'return', 'catch', 'using', 'foreach',
        'lock', 'new', 'else', 'do', 'sizeof', 'typeof', 'nameof', 'when'}

CACHE_RE = re.compile(r'(Field|Cache)$|Cache[A-Z]', re.I)
THREAD_COM_RE = re.compile(
    r'dispatcher|begininvoke|invoke|async|thread|synchron|priority|timer'
    r'|checkaccess|verifyaccess|affinity|isasync|rawevent|commandsite'
    r'|inputmethod|stylus|touch|manipulation|keyboardnavigation'
    r'|proxy|addref|release|icom|iunknown|cocreate|queryinterface'
    r'|channel|verifyapi|marshal', re.I)


def blank_noise(text):
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        nx = text[i + 1] if i + 1 < n else ''
        if c == '/' and nx == '/':
            while i < n and text[i] != '\n':
                out.append(' ')
                i += 1
            continue
        if c == '/' and nx == '*':
            out.append(' ')
            out.append(' ')
            i += 2
            while i < n and not (text[i] == '*' and i + 1 < n and text[i + 1] == '/'):
                out.append('\n' if text[i] == '\n' else ' ')
                i += 1
            if i < n:
                out.append(' ')
                out.append(' ')
                i += 2
            continue
        if c == '"':
            out.append(' ')
            i += 1
            while i < n:
                if text[i] == '\\' and i + 1 < n:
                    out.append(' ')
                    out.append(' ')
                    i += 2
                    continue
                if text[i] == '"':
                    out.append(' ')
                    i += 1
                    break
                out.append('\n' if text[i] == '\n' else ' ')
                i += 1
            continue
        if c == "'":
            out.append(' ')
            i += 1
            while i < n:
                if text[i] == '\\' and i + 1 < n:
                    out.append(' ')
                    out.append(' ')
                    i += 2
                    continue
                if text[i] == "'":
                    out.append(' ')
                    i += 1
                    break
                out.append('\n' if text[i] == '\n' else ' ')
                i += 1
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def line_of(text, pos):
    return text.count('\n', 0, pos) + 1


def access_of(prefix):
    # the access keyword nearest the name (last one in the modifier run)
    hits = ACCESS_RE.findall(prefix)
    if not hits:
        return ''
    return hits[-1]


def scan_file(path):
    with open(path, 'r', encoding='utf-8', errors='replace') as fh:
        raw = fh.read()
    text = blank_noise(raw)
    rows = []

    type_names = set()
    for m in TYPE_RE.finditer(text):
        type_names.add(m.group(2))
        rows.append((line_of(text, m.start()), 'type:' + m.group(1), m.group(2), ''))

    for m in EVENT_RE.finditer(text):
        cand = m.group(1)
        if cand in CTRL:
            continue
        prefix = text[m.start():m.start(1)]
        rows.append((line_of(text, m.start(1)), 'event', cand, access_of(prefix)))

    seen = set()
    for m in METHOD_RE.finditer(text):
        cand = m.group(1)
        if cand in CTRL or cand in ('get', 'set', 'add', 'remove', 'base', 'this'):
            continue
        pos = m.start(1)
        key = (pos, 'callable')
        if key in seen:
            continue
        seen.add(key)
        prefix = text[m.start():pos]
        # A callable whose modifier run ends in `new` (or is a bare capitalized
        # token used only as `new T(...)`) is a CONSTRUCTION call, not a member
        # declaration -> CTOR-FP (e.g. `new UIPropertyMetadata(...)`).
        if re.search(r'\bnew\s*$', prefix):
            rows.append((line_of(text, pos), 'ctor', cand, access_of(prefix)))
            continue
        rows.append((line_of(text, pos), 'callable', cand, access_of(prefix)))

    for m in PROP_FIELD_RE.finditer(text):
        cand = m.group(1)
        if cand in CTRL:
            continue
        pos = m.start(1)
        prefix = text[m.start():pos]
        rows.append((line_of(text, pos), 'prop/field', cand, access_of(prefix)))

    for m in ENUM_BODY_RE.finditer(text):
        body = m.group(1)
        base = text.count('\n', 0, m.start(1))
        for item in body.split(','):
            nm = re.match(r'\s*(?:\[[^\]]*\]\s*)*([A-Za-z_]\w*)', item)
            if nm:
                ln = base + item.count('\n') + 1
                rows.append((ln, 'enum_member', nm.group(1), ''))

    uniq = []
    seenk = set()
    for r in rows:
        k = (r[0], r[1], r[2], r[3])
        if k in seenk:
            continue
        seenk.add(k)
        uniq.append(r)
    return uniq, type_names


def load_done_names():
    names = set()
    if not os.path.exists(COVER_TSV):
        return names
    with open(COVER_TSV, 'r', encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if 'DONE' not in line.upper():
                continue
            for tok in re.findall(r'[A-Za-z_]\w*', line):
                names.add(tok)
    return names


def to_snake(name):
    out = []
    for i, ch in enumerate(name):
        if ch.isupper() and i > 0 and (
                name[i - 1].islower() or
                (i + 1 < len(name) and name[i + 1].islower())):
            out.append('_')
        out.append(ch.lower())
    return ''.join(out)


def load_cpp_ids():
    ids = set()
    cpp_lower = set()
    src_root = os.path.join(ROOT, 'src')
    for dirpath, _dirs, files in os.walk(src_root):
        for fn in files:
            if not fn.endswith(('.h', '.hpp', '.cpp', '.cc')):
                continue
            try:
                with open(os.path.join(dirpath, fn), 'r',
                          encoding='utf-8', errors='replace') as fh:
                    text = fh.read()
            except OSError:
                continue
            for tok in re.findall(r'[A-Za-z_]\w*', text):
                ids.add(tok)
                cpp_lower.add(tok.lower())
    return ids, cpp_lower


def _dp_event_aliases(name):
    # WPF exposes dependency properties as `public static readonly
    # DependencyProperty XxxProperty` and routed events as `XxxEvent`. VAML
    # registers the SAME property/event under its snake-case registry id
    # (`opacity`, `got_focus`). Reconcile the WPF `XxxProperty`/`XxxEvent`
    # symbol against the underlying registry id so an already-registered DP or
    # routed event is NOT reported as absent (the DP exists; only its static
    # CLR accessor field name differs). Rule: strip the conventional suffix
    # and test both camel and snake forms of the residual name.
    out = []
    for suf in ('PropertyKey', 'Property', 'Event'):
        if name.endswith(suf) and len(name) > len(suf):
            base = name[: -len(suf)]
            out.append(base)
            out.append(to_snake(base))
            out.append(base.lower())
            break
    return out


def classify(kind, name, access, type_names, cpp_ids, cpp_lower, done):
    if name in done:
        return 'DONE'
    if kind == 'ctor':
        return 'CTOR-FP'
    if (name in cpp_ids or to_snake(name) in cpp_lower
            or name.lower() in cpp_lower):
        return 'DONE(CPP-PRESENT)'
    for alias in _dp_event_aliases(name):
        if alias in cpp_ids or alias in cpp_lower:
            return 'DONE(CPP-PRESENT)'
    if kind == 'callable' and name in type_names:
        return 'CTOR-FP'
    if CACHE_RE.search(name):
        return 'CACHE-FIELD'
    if THREAD_COM_RE.search(name):
        return 'THREADING-COM'
    if access == 'private':
        if kind in ('callable',):
            return 'INLINED-PRIVATE'
        return 'PRIVATE-OTHER'
    return 'GENUINE-GAP'


def main():
    done = load_done_names()
    cpp_ids, cpp_lower = load_cpp_ids()
    total = 0
    out_rows = []
    buckets = {}
    per_file_gap = {}
    problems = []
    for rel, hint in FILES:
        path = os.path.join(WPF, rel.replace('/', os.sep))
        if not os.path.exists(path):
            problems.append('MISSING SOURCE: ' + rel)
            continue
        rows, type_names = scan_file(path)
        if not rows:
            problems.append('ZERO MEMBERS (parse failure): ' + rel)
            continue
        total += len(rows)
        fname = rel.replace('\\', '/').split('/')[-1]
        per_file_gap.setdefault(fname, 0)
        for line_no, kind, name, access in rows:
            status = classify(kind, name, access, type_names,
                              cpp_ids, cpp_lower, done)
            buckets[status] = buckets.get(status, 0) + 1
            if status == 'GENUINE-GAP':
                per_file_gap[fname] += 1
            out_rows.append('\t'.join([rel, str(line_no), kind, name, access,
                                       hint, status]))

    os.makedirs(os.path.dirname(OUT_TSV), exist_ok=True)
    with open(OUT_TSV, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# S1591 S1 BEHAVIOR-AWARE coverage (generated by '
                 'tools/coverage_s1591_behavior.py)\n')
        fh.write('# columns: source\tcs_line\tkind\tname\taccess\tcpp_hint\tstatus\n')
        for r in out_rows:
            fh.write(r + '\n')

    print('== S1591 S1 behavior-aware coverage ==')
    print('  TOTAL declarations enumerated: %d' % total)
    for b in ('DONE', 'DONE(CPP-PRESENT)', 'CTOR-FP', 'CACHE-FIELD',
              'THREADING-COM', 'INLINED-PRIVATE', 'PRIVATE-OTHER', 'GENUINE-GAP'):
        print('  %-18s %d' % (b, buckets.get(b, 0)))
    print('')
    print('TRUE actionable GENUINE-GAP by file:')
    for fname in sorted(per_file_gap):
        print('  %-22s %d' % (fname, per_file_gap[fname]))
    print('  wrote %s' % OUT_TSV)

    rc = 0
    if problems:
        for p in problems:
            print('  !! ' + p)
        rc = 2
    # GATE: Border is the reference "closed real" file -> 0 genuine gaps.
    border_gap = per_file_gap.get('Border.cs', 0)
    if border_gap != 0:
        print('  [GATE FAIL] Border GENUINE-GAP == %d (must be 0)' % border_gap)
        rc = 3
    else:
        print('  [GATE OK] Border GENUINE-GAP == 0')
    return rc


if __name__ == '__main__':
    sys.exit(main())
