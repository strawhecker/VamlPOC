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
    if i >= 0:
        s = s[i:]
    j = s.rfind('}')
    if j >= 0:
        s = s[:j + 1] + '\n'
    return s


raw = []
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
            if 'PropertyId id_' in s and 'DependencyProperty' in s and len(s) > 15000:
                raw.append((mt, len(s), s, jf))

raw.sort(key=lambda r: r[0], reverse=True)
print('raw candidates:', len(raw))
best = None
for mt, rl, s, jf in raw[:12]:
    c = clean(s)
    ok = ('#pragma once' in c and c.rstrip().endswith('}') and c.count('= 0') == 0
          and 'vaml_viewer' not in c and 'PropertyId id_' in c)
    print(time.strftime('%H:%M:%S', time.localtime(mt)), 'rawLen', rl, 'cleanLen', len(c),
          'abstract', c.count('= 0'), 'decoy', 'vaml_viewer' in c,
          'pragmaStart', c.lstrip().startswith('#pragma once'), 'OK' if ok else '')
    if ok and best is None:
        best = (mt, c)

if best is not None:
    mt, c = best
    open(OUT, 'w', encoding='utf-8').write(c)
    print('WROTE', OUT, 'len', len(c), 'time', time.strftime('%H:%M:%S', time.localtime(mt)))
    print('HEAD', repr(c[:70]))
    print('TAIL', repr(c[-70:]))
else:
    print('NO CLEAN CONCRETE CANDIDATE')
