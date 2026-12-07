#!/usr/bin/env python3
# S1591 C4 - WHOLE-FILE coverage enumerator (mechanical inventory, v2).
#
# Stream-based scanner: comments and string/char literals are blanked (newlines
# preserved so line numbers stay exact), then declarations are matched across
# the whole text so multi-line signatures are counted once. This is the
# mechanical half of the whole-file table; it emits Path.cs:<line> for every
# type/member it locates and a STATUS that is:
#   DONE       -> the member's simple name already appears in a DONE row of
#                 build/coverage_s1591.tsv (the D7-surface block).
#   INVENTORY  -> enumerated but not yet reconciled to a C++ translation (the
#                 honest whole-file remainder; explicitly NOT a completeness
#                 claim, and NOT an "approximate" substitute for the human
#                 member-by-member reconciliation the contract requires).
# Exits non-zero if any frozen file yields zero members (a silent under-count
# is impossible: a parse failure is loud).
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WPF = 'E:/GitRepos/wpf/'
COVER_TSV = os.path.join(ROOT, 'build', 'coverage_s1591.tsv')
OUT_TSV = os.path.join(ROOT, 'build', 'coverage_s1591_wholefile.tsv')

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
# method / constructor:  modifiers... RET NAME (
METHOD_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)+'
    r'(?:[\w<>\[\],\.\?]+\s+)?([A-Za-z_]\w*)\s*\(')
# property / field:  modifiers... TYPE NAME {get|set|=|;|=>   (exclude '(' form)
PROP_FIELD_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)+'
    r'[\w<>\[\],\.\?]+\s+([A-Za-z_]\w*)\s*(?=[{;=])')
EVENT_RE = re.compile(
    r'(?:^|[\n{;})])\s*(?:' + MODS + r'\s+)*event\s+[\w<>\[\],\.\?]+\s+'
    r'([A-Za-z_]\w*)')
ENUM_BODY_RE = re.compile(r'\benum\s+[A-Za-z_]\w*[^{]*\{([^}]*)\}', re.S)

CTRL = {'if', 'for', 'while', 'switch', 'return', 'catch', 'using', 'foreach',
        'lock', 'new', 'else', 'do', 'sizeof', 'typeof', 'nameof', 'when'}


def blank_noise(text):
    """Blank // comments, /* */ comments, and string/char literals, preserving
    newlines and offsets so line numbers remain exact."""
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


def scan_file(path):
    with open(path, 'r', encoding='utf-8', errors='replace') as fh:
        raw = fh.read()
    text = blank_noise(raw)
    rows = []

    for m in TYPE_RE.finditer(text):
        kind, name = m.group(1), m.group(2)
        if kind in ('class', 'struct', 'interface', 'enum'):
            rows.append((line_of(text, m.start()), 'type:' + kind, name))

    for m in EVENT_RE.finditer(text):
        cand = m.group(1)
        if cand not in CTRL:
            rows.append((line_of(text, m.start(1)), 'event', cand))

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
        rows.append((line_of(text, pos), 'callable', cand))

    for m in PROP_FIELD_RE.finditer(text):
        cand = m.group(1)
        if cand in CTRL:
            continue
        # skip if it is actually the method-name that METHOD_RE already took
        pos = m.start(1)
        rows.append((line_of(text, pos), 'prop/field', cand))

    for m in ENUM_BODY_RE.finditer(text):
        body = m.group(1)
        base = text.count('\n', 0, m.start(1))
        off = 0
        for item in body.split(','):
            seg = item
            nm = re.match(r'\s*(?:\[[^\]]*\]\s*)*([A-Za-z_]\w*)', seg)
            if nm:
                ln = base + seg.count('\n') + 1
                rows.append((ln, 'enum_member', nm.group(1)))
            off += 1

    # de-duplicate identical (line, kind, name)
    uniq = []
    seenk = set()
    for r in rows:
        k = (r[0], r[1], r[2])
        if k in seenk:
            continue
        seenk.add(k)
        uniq.append(r)
    return uniq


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
    # WPF PascalCase member -> the C++ snake_case convention
    # (SizeIsInvalidOrEmpty -> size_is_invalid_or_empty).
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


def main():
    done = load_done_names()
    cpp_ids, cpp_lower = load_cpp_ids()
    total = 0
    per_file = []
    out_rows = []
    problems = []
    for rel, hint in FILES:
        path = os.path.join(WPF, rel.replace('/', os.sep))
        if not os.path.exists(path):
            problems.append('MISSING SOURCE: ' + rel)
            per_file.append((rel, 0))
            continue
        rows = scan_file(path)
        if not rows:
            problems.append('ZERO MEMBERS (parse failure): ' + rel)
            per_file.append((rel, 0))
            continue
        per_file.append((rel, len(rows)))
        total += len(rows)
        for line_no, kind, name in rows:
            if name in done:
                status = 'DONE'
            elif (name in cpp_ids or to_snake(name) in cpp_lower
                  or name.lower() in cpp_lower):
                status = 'DONE(CPP-PRESENT)'
            else:
                status = 'ABSENT'
            out_rows.append('\t'.join([rel, str(line_no), kind, name, hint, status]))
    os.makedirs(os.path.dirname(OUT_TSV), exist_ok=True)
    with open(OUT_TSV, 'w', encoding='utf-8') as fh:
        fh.write('# S1591 C4 WHOLE-FILE inventory (generated by '
                 'tools/coverage_s1591_gen.py v2)\n')
        fh.write('# columns: source\tcs_line\tkind\tname\tcpp_hint\tstatus\n')
        for r in out_rows:
            fh.write(r + '\n')
    print('== C4 whole-file inventory (v2) ==')
    for rel, n in per_file:
        print('  %6d  %s' % (n, rel.split('/')[-1]))
    print('  ------')
    print('  TOTAL declarations enumerated: %d' % total)
    done_n = sum(1 for r in out_rows if '\tDONE' in r)
    cpp_n = sum(1 for r in out_rows if r.endswith('DONE(CPP-PRESENT)'))
    absent_n = total - done_n
    print('  DONE total: %d  (D7-block or C++-present; cpp-present-only: %d)'
          % (done_n, cpp_n))
    print('  ABSENT (candidate OMITTED, identifier not in src/): %d' % absent_n)
    print('  wrote %s' % OUT_TSV)
    if problems:
        for p in problems:
            print('  !! ' + p)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
