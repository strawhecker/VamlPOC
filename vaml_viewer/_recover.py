import glob
import json
import os

SESS = r'C:\Users\straw\.continueVS\sessions'
OUT = r'E:\GitRepos\VamlPOC\build\_s1582_bk\recovered'
os.makedirs(OUT, exist_ok=True)

# name -> (relative live path, list of distinctive markers)
TARGETS = {
    'DependencyProperty.h':  ('src/core/include/vaml/core/DependencyProperty.h',  ['class VAML_CORE_EXPORT DependencyProperty']),
    'FrameworkElement.h':    ('src/core/include/vaml/core/FrameworkElement.h',    ['class VAML_CORE_EXPORT FrameworkElement']),
    'Shouldly.h':            ('src/core/include/vaml/assert/Shouldly.h',          ['ShouldlyString', 'SHOULD(']),
    'property_bindable.h':   ('src/core/include/vaml/mvvm/property_bindable.h',   ['property_bindable']),
    'FrameworkElement.cpp':  ('src/core/src/FrameworkElement.cpp',                ['FrameworkElement::FrameworkElement', 'FrameworkElement::']),
    'UIElement.cpp':         ('src/core/src/UIElement.cpp',                       ['UIElement::UIElement', 'UIElement::']),
    'BindingExpression.cpp': ('src/core/src/BindingExpression.cpp',               ['BindingExpression::BindingExpression', 'BindingExpression::']),
    'StyleApplier.cpp':      ('src/core/src/StyleApplier.cpp',                    ['StyleApplier::StyleApplier', 'StyleApplier::']),
    'EnumDomainRegistry.cpp':('src/core/src/EnumDomainRegistry.cpp',              ['EnumDomainRegistry::EnumDomainRegistry', 'EnumDomainRegistry::']),
    'ObservableObject.cpp':  ('src/core/src/ObservableObject.cpp',                ['ObservableObject::ObservableObject', 'ObservableObject::']),
    'VamlReader.cpp':        ('src/core/src/VamlReader.cpp',                      ['VamlReader::VamlReader', 'VamlReader::']),
    'DualPathParity.cpp':    ('src/tools/src/parity/DualPathParity.cpp',          ['DualPathParity']),
}


def walk(o, out):
    if isinstance(o, str):
        out.append(o)
    elif isinstance(o, dict):
        for v in o.values():
            walk(v, out)
    elif isinstance(o, list):
        for v in o:
            walk(v, out)


def looks_source(s):
    return ('#include' in s) or ('#pragma' in s) or ('namespace ' in s) or ('SHOULD(' in s)


files = glob.glob(os.path.join(SESS, '*.jsonl'))
print('scanning %d session files' % len(files))

for name, (rel, markers) in TARGETS.items():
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
                        if (len(s) > len(best)
                                and any(m in s for m in markers)
                                and looks_source(s)):
                            best = s
                            bestsrc = os.path.basename(jf)
        except Exception:
            pass
    outp = os.path.join(OUT, name)
    with open(outp, 'w', encoding='utf-8') as fh:
        fh.write(best)
    first = best.split('\n', 1)[0][:60] if best else ''
    print('%-26s len=%-8d src=%-40s %s' % (name, len(best), bestsrc, first))
