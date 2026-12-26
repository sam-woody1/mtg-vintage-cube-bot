// Rules audit group gaps: what engine mutations showed no other test would notice (see README.md here).
#include "audit.h"

namespace audit_gaps_group {
#include "c2_h.h"
namespace p_gaps {
#include "gaps.inc"
}
namespace p_found {
#include "found.inc"
}
namespace p_refusals {
#include "refusals.inc"
}
}

std::vector<audit_probe> audit_probes_gaps() {
    return {
        {"gaps", [] { audit_gaps_group::p_gaps::probe(); }},
        {"found", [] { audit_gaps_group::p_found::probe(); }},
        {"refusals", [] { audit_gaps_group::p_refusals::probe(); }},
    };
}
