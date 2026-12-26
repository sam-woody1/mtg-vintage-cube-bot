// Rules audit group pauses: more cube cards whose texts meet in ways nobody had tried (see README.md here).
#include "audit.h"

namespace audit_pauses_group {
#include "c2_h.h"
namespace p_pauses_a {
#include "pauses_a.inc"
}
namespace p_pauses_b {
#include "pauses_b.inc"
}
namespace p_pauses_c {
#include "pauses_c.inc"
}
namespace p_pauses_d {
#include "pauses_d.inc"
}
namespace p_pauses_e {
#include "pauses_e.inc"
}
namespace p_pauses_z {
#include "pauses_z.inc"
}
}

std::vector<audit_probe> audit_probes_pauses() {
    return {
        {"pauses_a", [] { audit_pauses_group::p_pauses_a::probe(); }},
        {"pauses_b", [] { audit_pauses_group::p_pauses_b::probe(); }},
        {"pauses_c", [] { audit_pauses_group::p_pauses_c::probe(); }},
        {"pauses_d", [] { audit_pauses_group::p_pauses_d::probe(); }},
        {"pauses_e", [] { audit_pauses_group::p_pauses_e::probe(); }},
        {"pauses_z", [] { audit_pauses_group::p_pauses_z::probe(); }},
    };
}
