import re

p = r"E:\GitRepos\VamlPOC\src\core\include\vaml\core\DependencyProperty.h"
s = open(p, encoding="utf-8").read()
orig = s

pats = [
    # Register(std::string_view name, ValueType, std::string_view ownerTypeId, PropertyMetadata)
    r"    \[\[nodiscard\]\] static DependencyProperty& Register\(\s*std::string_view name,\s*ValueType type,\s*std::string_view ownerTypeId,\s*PropertyMetadata metadata\);\s*\n",
    # TryGet(std::string_view name, std::string_view owner) noexcept
    r"    \[\[nodiscard\]\] static const DependencyProperty\* TryGet\(std::string_view name,\s*std::string_view owner\) noexcept;\s*\n",
    # Get(std::string_view name, std::string_view owner)
    r"    \[\[nodiscard\]\] static const DependencyProperty& Get\(std::string_view name,\s*std::string_view owner\);\s*\n",
    # ResolveForElement(std::string_view name, std::string_view elementTypeName) noexcept
    r"    \[\[nodiscard\]\] static const DependencyProperty\* ResolveForElement\(\s*std::string_view name,\s*std::string_view elementTypeName\) noexcept;\s*\n",
    # owner_type_name()
    r"    \[\[nodiscard\]\] std::string owner_type_name\(\) const;\s*\n",
    # describe()
    r"    \[\[nodiscard\]\] std::string describe\(\) const;\s*\n",
    # cold_name()
    r"    \[\[nodiscard\]\] std::string cold_name\(\) const;\s*\n",
]

for i, pat in enumerate(pats):
    s2, n = re.subn(pat, "", s, flags=re.S)
    print(f"pat[{i}] removed {n}")
    s = s2

open(p, "w", encoding="utf-8", newline="").write(s)
print("changed:", s != orig)
print("remaining std::string_view:", s.count("std::string_view"))
print("remaining std::string :", s.count("std::string "))
print("owner_type_name decl present:", "owner_type_name() const;" in s)
print("describe decl present:", "describe() const;" in s)
print("cold_name decl present:", "cold_name() const;" in s)
print("ResolveForElement decl present:", "ResolveForElement(" in s)
print("Register(string_view) present:", "std::string_view ownerTypeId" in s)
print("Register(PropertyId) present:", "Register(\n        PropertyId id" in s or "PropertyId id, ValueType" in s)
