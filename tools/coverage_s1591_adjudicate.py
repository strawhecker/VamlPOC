#!/usr/bin/env python3
"""S1591 C4 tail - adjudicate the ABSENT whole-file rows.

Reads build/coverage_s1591_wholefile.tsv (cols: source, cs_line, kind, name,
cpp_hint, status) and buckets every ABSENT member into the translation-contract
exclusion categories, leaving GENUINE-GAP as the true untranslated remainder.
Name keyword triage (a prioritisation pass, not a final per-member ruling).

Buckets:
  OMITTED-THREADING   Dispatcher / Invoke / async / timer / affinity machinery
  OMITTED-GC          InheritanceContext / WeakReference / Freezable rooting
  OMITTED-AUTOMATION  AutomationPeer / providers / patterns
  GENUINE-GAP         none of the above -> real translation debt
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'build', 'coverage_s1591_wholefile.tsv')
OUT = os.path.join(ROOT, 'build', 'coverage_s1591_adjudicated.tsv')

THREADING = re.compile(
    r'dispatcher|begininvoke|invoke|async|thread|synchron|priority|timer'
    r'|checkaccess|verifyaccess|affinity|isasync|send\b|post|rawevent|commandsite'
    r'|inputmethod|stylus|touch|manipulation|keyboardnavigation', re.I)
GC = re.compile(r'inheritancecontext|inheritancebehavior|weakreference|freezable|inheritance', re.I)
AUTOMATION = re.compile(r'automation|peer|provider|pattern|uiautomation', re.I)


def classify(name):
    if THREADING.search(name):
        return 'OMITTED-THREADING'
    if GC.search(name):
        return 'OMITTED-GC'
    if AUTOMATION.search(name):
        return 'OMITTED-AUTOMATION'
    return 'GENUINE-GAP'


def main():
    if not os.path.exists(SRC):
        sys.stderr.write('missing %s; run coverage_s1591_gen.py first\n' % SRC)
        return 2
    buckets = {}
    per_file = {}
    out_rows = []
    with open(SRC, 'r', encoding='utf-8') as fh:
        for line in fh:
            if line.startswith('#'):
                out_rows.append(line.rstrip('\n').split('\t'))
                continue
            parts = line.rstrip('\n').split('\t')
            if len(parts) < 6:
                out_rows.append(parts)
                continue
            fq, lineno, kind, name, cpp_hint, status = parts[:6]
            if status != 'ABSENT':
                out_rows.append((fq, lineno, kind, name, cpp_hint, status))
                continue
            bucket = classify(name)
            buckets[bucket] = buckets.get(bucket, 0) + 1
            per_file.setdefault(fq, {}).setdefault(bucket, 0)
            per_file[fq][bucket] += 1
            out_rows.append((fq, lineno, kind, name, cpp_hint, bucket))

    with open(OUT, 'w', encoding='utf-8', newline='\n') as fh:
        for r in out_rows:
            fh.write('\t'.join(r) + '\n')

    print('ADJUDICATION of ABSENT rows:')
    for b in ('OMITTED-THREADING', 'OMITTED-GC', 'OMITTED-AUTOMATION', 'GENUINE-GAP'):
        print('  %-20s %d' % (b, buckets.get(b, 0)))
    print('  %-20s %d' % ('TOTAL ABSENT', sum(buckets.values())))
    print('')
    print('GENUINE-GAP by file:')
    for fq in sorted(per_file):
        g = per_file[fq].get('GENUINE-GAP', 0)
        if g:
            print('  %-30s %d' % (fq.replace('\\', '/').split('/')[-1], g))
    print('')
    print('wrote %s' % OUT)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
