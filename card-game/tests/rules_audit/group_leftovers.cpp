// Rules audit group leftovers: more cube cards whose texts meet in ways nobody had tried (see README.md here).
#include "audit.h"

namespace audit_leftovers_group {
#include "c2_h.h"
namespace p_leftovers_a {
#include "leftovers_a.inc"
}
namespace p_leftovers_b {
#include "leftovers_b.inc"
}
namespace p_leftovers_c {
#include "leftovers_c.inc"
}
namespace p_leftovers_d {
#include "leftovers_d.inc"
}
namespace p_leftovers_e {
#include "leftovers_e.inc"
}
namespace p_leftovers_f {
#include "leftovers_f.inc"
}
namespace p_leftovers_g {
#include "leftovers_g.inc"
}
namespace p_leftovers_i {
#include "leftovers_i.inc"
}
namespace p_leftovers_k {
#include "leftovers_k.inc"
}
namespace p_leftovers_l {
#include "leftovers_l.inc"
}
namespace p_leftovers_j1_a {
#include "leftovers_j1_a.inc"
}
namespace p_leftovers_j1_b {
#include "leftovers_j1_b.inc"
}
namespace p_leftovers_j2_a {
#include "leftovers_j2_a.inc"
}
}

std::vector<audit_probe> audit_probes_leftovers() {
    return {
        {"leftovers_a", [] { audit_leftovers_group::p_leftovers_a::probe(); }},
        {"leftovers_b", [] { audit_leftovers_group::p_leftovers_b::probe(); }},
        {"leftovers_c", [] { audit_leftovers_group::p_leftovers_c::probe(); }},
        {"leftovers_d", [] { audit_leftovers_group::p_leftovers_d::probe(); }},
        {"leftovers_e", [] { audit_leftovers_group::p_leftovers_e::probe(); }},
        {"leftovers_f", [] { audit_leftovers_group::p_leftovers_f::probe(); }},
        {"leftovers_g", [] { audit_leftovers_group::p_leftovers_g::probe(); }},
        {"leftovers_i", [] { audit_leftovers_group::p_leftovers_i::probe(); }},
        {"leftovers_k", [] { audit_leftovers_group::p_leftovers_k::probe(); }},
        {"leftovers_l", [] { audit_leftovers_group::p_leftovers_l::probe(); }},
        {"leftovers_j1_a", [] { audit_leftovers_group::p_leftovers_j1_a::probe(); }},
        {"leftovers_j1_b", [] { audit_leftovers_group::p_leftovers_j1_b::probe(); }},
        {"leftovers_j2_a", [] { audit_leftovers_group::p_leftovers_j2_a::probe(); }},
    };
}
