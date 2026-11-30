import glob, json, os, time

SESS = r'C:\Users\straw\.continueVS\sessions'
OUT = r'E:\GitRepos\VamlPOC\build\_s1582_bk\recovered\dph_clean.h'
cut = time.time() - 2 * 86400


def strs(o, acc):
    if isinstance(o, str):
        acc.append(o)
    elif isinstance(o, dict):
        for v in o.values():
            strs(v, acc)
    elif isinstance(o, list):
        for v in o:
            strs(v, acc)


def clean(s):
    i = s.find('#pragma once')
    if i < 0:
        i = s.find('#pragma  once')
    if i >= 0:
        s = s[i:]
    j = s.rfind('}')
    if j >= 0:
        s = s[:j + 1] + '\n'
    return s


cand = []
for jf in glob.glob(os.path.join(SESS, '*.jsonl')):
    mt = os.path.getmtime(jf)
    if mt < cut:
        continue
    for line in open(jf, encoding='utf-8', errors='ignore'):
        if 'DependencyProperty' not in line or 'PropertyId id_' not in line:
            continue
        try:
            o = json.loads(line)
        except Exception:
            continue
        acc = []
        strs(o, acc)
        for s in acc:
            if ('PropertyId id_' in s and '= 0;' not in s and 'vaml_viewer' not in s
                    and 'DependencyProperty' in s and len(s) > 15000):
                c = clean(s)
                if '#pragma once' in c and c.rstrip().endswith('}'):
                    cand.append((mt, len(c), c, jf))

cand.sort(key=lambda r: r[0], reverse=True)
print('candidates:', len(cand))
if cand:
    mt, ln, c, jf = cand[0]
    open(OUT, 'w', encoding='utf-8').write(c)
    print('WROTE', OUT, ln, 'from', os.path.basename(jf), 'time', time.ctime(mt))
    print('HEAD:', repr(c[:70]))
    print('TAIL:', repr(c[-70:]))
    print('purevirt:', c.count('= 0'), 'has_id_:', 'PropertyId id_' in c)
else:
    print('NONE')
