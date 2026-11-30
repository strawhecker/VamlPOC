// VAML PropertyId -- the numeric identity value is header-inline in PropertyId.h.
//
// The COLD name<->number codec -- the seam tables, cold_of / find /
// diagnostic_*, resolve_attribute / resolve_dotted, owner_id_of / find_owner_id /
// owner_name_of, and the ALIAS domain -- all live in PropertyCodec.cpp now.
//
// PropertyId / OwnerID / ObjectID and parent_of are fully constexpr in
// PropertyId.h; nothing but the header include belongs in this translation unit.
#include "vaml/core/PropertyId.h"
