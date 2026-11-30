import os, re

root = r'E:\GitRepos\VamlPOC'

files = [
    'src/core/src/EnumDomainRegistry.cpp',
    'src/core/src/StyleApplier.cpp',
    'src/core/src/VamlReader.cpp',
    'src/core/src/BindingExpression.cpp',
    'src/core/src/ObservableObject.cpp',
    'src/tools/src/parity/DualPathParity.cpp',
    'src/core/include/vaml/mvvm/property_bindable.h',
]

reps = [
    ('vaml::PropertyId::cold_of(', 'vaml::codec::cold_of('),
    ('PropertyId::cold_of(', 'codec::cold_of('),
    ('vaml::PropertyId::diagnostic_name(', 'vaml::codec::diagnostic_name('),
    ('PropertyId::diagnostic_name(', 'codec::diagnostic_name('),
    ('vaml::DependencyProperty::ResolveForElement(', 'vaml::codec::resolve_for_element('),
    ('DependencyProperty::ResolveForElement(', 'codec::resolve_for_element('),
]

for rel in files:
    p = os.path.join(root, rel.replace('/', os.sep))
    with open(p, encoding='utf-8') as fh:
        s = fh.read()
    o = s
    for a, b in reps:
        s = s.replace(a, b)
    if 'codec::' in s and 'vaml/core/PropertyCodec.h' not in s:
        if '#include "vaml/core/PropertyId.h"' in s:
            s = s.replace('#include "vaml/core/PropertyId.h"',
                          '#include "vaml/core/PropertyId.h"\n#include "vaml/core/PropertyCodec.h"', 1)
        else:
            m = re.search(r'#include[^\n]*\n', s)
            if m:
                s = s[:m.end()] + '#include "vaml/core/PropertyCodec.h"\n' + s[m.end():]
    if s != o:
        with open(p, 'w', encoding='utf-8') as fh:
            fh.write(s)
    print(('changed ' if s != o else 'same    ') + rel)
