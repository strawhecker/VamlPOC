import os, sys, re
sys.path.insert(0, 'tools')
import property_id_gen as g

root = os.getcwd()
funcs = [
    re.compile(r'(?<![A-Za-z0-9_])cold_of\s*\('),
    re.compile(r'(?<![A-Za-z0-9_])id_of\s*\('),
    re.compile(r'(?<![A-Za-z0-9_])try_id\s*\('),
    re.compile(r'(?<![A-Za-z0-9_])try_find\s*\('),
    re.compile(r'PropertyId\s*::\s*find\s*\('),
]
skip = {'build', '.git', 'third_party', 'tools'}
bad = []
for dp, dn, fs in os.walk(root):
    dn[:] = [d for d in dn if d not in skip]
    for f in fs:
        if not f.endswith(('.h', '.hpp', '.cpp', '.inl')):
            continue
        fp = os.path.join(dp, f)
        st = g.strip_comments(g.read_text(fp))
        for pat in funcs:
            for m in pat.finditer(st):
                paren, end, args = g._find_call_span(st, m)
                parts = g.split_top_commas(args)
                if len(parts) >= 2 and g.literal_value(parts[1]) is not None:
                    bad.append((os.path.relpath(fp, root), g.line_of(st, m.start()), parts[1]))

print('STRING-LITERAL OWNER SITES:', len(bad))
for b in bad[:40]:
    print('  ', b)

# DependencyProperty owner identity is NUMERIC (WPF `_ownerType`, DependencyProperty.cs:1137).
dph = g.read_text(os.path.join(root, 'src', 'core', 'include', 'vaml', 'core', 'DependencyProperty.h'))
dpc = g.read_text(os.path.join(root, 'src', 'core', 'src', 'DependencyProperty.cpp'))
checks = []
checks.append(('DependencyProperty stores OwnerID ownerTypeId_',
               re.search(r'OwnerID\s+ownerTypeId_;', dph) is not None))
checks.append(('DependencyProperty has NO std::string ownerTypeId_',
               re.search(r'std::string\s+ownerTypeId_;', dph) is None))
checks.append(('DependencyProperty has owner_type_name() projection',
               re.search(r'std::string\s+owner_type_name\(\)\s+const;', dph) is not None))
checks.append(('ctor folds owner string via owner_id_of',
               re.search(r'ownerTypeId_\(owner_id_of\(ownerTypeId\)\)', dpc) is not None))
checks.append(('id_ derived from numeric owner',
               re.search(r'cold_of\(name_,\s*ownerTypeId_\)', dpc) is not None))
dep_ok = all(ok for _, ok in checks)
for label, ok in checks:
    print(('  OK  ' if ok else '  FAIL') + '  ' + label)
if bad or not dep_ok:
    sys.exit(1)
