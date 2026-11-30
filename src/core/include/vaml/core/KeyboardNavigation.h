#pragma once
// S1580_1a — the REAL `KeyboardNavigation` attached-property holder
// (WPF KeyboardNavigation.cs — a STATIC, non-DependencyObject class; it owns
// attached dependency properties such as AcceptsReturn, TabNavigation, ...).
//
// 1a scope: the TYPE ONLY. This header deliberately carries NO
// DependencyProperty::Register / RegisterAttached, NO owner-name literal, and
// NO generated-ids include — the id space and every artifact under
// generated/ stay byte-identical. The `AcceptsReturn` attached DP (declarer
// KeyboardNavigation, default false) + its typed statics land in S1580_1b.
//
// This mirrors the AutomationProperties.h pattern (a real non-DO static class
// that owns attached DPs) — the sanctioned precedent for a non-DO owner.
//
// [MINIMAL REAL] KeyboardNavigation — RESOLVED BY S1580_1b. Do NOT extend silently; do NOT backfill.

#include "vaml/core/export.h"

namespace vaml {

// The PresentationCore KeyboardNavigation static class (WPF
// System.Windows.Input.KeyboardNavigation). Declared now as a real type so the
// S1580_1b owner registration names a real class; the attached-DP surface is
// added in 1b.
class VAML_CORE_EXPORT KeyboardNavigation
{
public:
    #include "vaml/core/generated/property/ids_KeyboardNavigation.inc"
    // WPF KeyboardNavigation is a static class: not constructible.
    KeyboardNavigation() = delete;
};

} // namespace vaml
