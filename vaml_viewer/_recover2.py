import glob
import json
import os

SESS = r'C:\Users\straw\.continueVS\sessions'
OUT = r'E:\GitRepos\VamlPOC\build\_s1582_bk\recovered'
os.makedirs(OUT, exist_ok=True)

TARGETS = {
    'DependencyProperty.h':  ('class VAML_CORE_EXPORT DependencyProperty',),
    'FrameworkElement.h':    ('class VAML_CORE_EXPORT FrameworkElement',),
    'Shouldly.h':            ('ShouldlyString',),
    'property_bindable.h':   ('property_bindable',),
    'FrameworkElement.cpp':  ('FrameworkElement::FrameworkElement',),
    'UIElement.cpp':         ('UIElement::UIElement',),
    'BindingExpression.cpp': ('BindingExpression::BindingExpression',),
    'StyleApplier.cpp':      ('StyleApplier::StyleApplier', 'StyleApplier::Apply'),
    'EnumDomainRegistry.cpp':('EnumDomainRegistry::EnumDomainRegistry', 'EnumDomainRegistry::'),
    'ObservableObject.cpp':  ('ObservableObject::ObservableObject',),
    'VamlReader.cpp':        ('VamlReader::VamlReader',),
    'DualPathParity.cpp':    ('DualPathParity',),
}

STARTS = ('#include', '#pragma', '//', '/*', 'class', 'namespace', 'template',
          '#define', 'using', '#ifndef', 'struct', '/*')
PROSE = (' Let me ', 'I have', '```', 'destroyed', 'recover', 'I need to',
         'I will', 'plan for', 'I can see', 'Now I', 'I should', 'I will', 'Note:')


def walk(o, out):
    if isinstance(o, str):
        out.append(o)
    elif isinstance(o, dict):
        for v in o.values():
            walk(v, out)
    elif isinstance(o, list):
        for v in o:
            walk(v, out)


def valid(s, markers):
    st = s.lstrip()
    if len(st) < 200:
        return False
    if not st.startswith(STARTS):
        return False
    if not any(m in s for m in markers):
        return False
    if any(p in s for p in PROSE):
        return False
    if '{' not in s:
        return False
    if s.count(';') < 8 and 'SHOULD(' not in s:
        return False
    return True


files = sorted(glob.glob(os.path.join(SESS, '*.jsonl')))
print('scanning %d session files' % len(files))

for name, markers in TARGETS.items():
    best = ''
    bestsrc = ''
    for jf in files:
        try:
            with open(jf, encoding='utf-8', errors='ignore') as fh:
                for line in fh:
                    if not any(m in line for m in markers):
                        continue
                    try:
                        obj = json.loads(line)
                    except Exception:
                        continue
                    bucket = []
                    walk(obj, bucket)
                    for s in bucket:
                        if len(s) > len(best) and valid(s, markers):
                            best = s
                            bestsrc = os.path.basename(jf)
        except Exception:
            pass
    outp = os.path.join(OUT, name)
    with open(outp, 'w', encoding='utf-8') as fh:
        fh.write(best)
    lines = best.splitlines()
    f = lines[0][:64] if lines else ''
    l = lines[-1][:40] if lines else ''
    print('%-26s len=%-7d lines=%-6d src=%s' % (name, len(best), len(lines), bestsrc))
    print('    FIRST: %s' % f)
    print('    LAST : %s' % l)
