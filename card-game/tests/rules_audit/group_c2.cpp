// Rules audit group c2 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_c2 {
#include "c2_h.h"
namespace p_c2_a {
#include "c2_a.inc"
}
namespace p_c2_b {
#include "c2_b.inc"
}
namespace p_c2_c {
#include "c2_c.inc"
}
namespace p_c2_d {
#include "c2_d.inc"
}
namespace p_c2_f {
#include "c2_f.inc"
}
namespace p_c2_g {
#include "c2_g.inc"
}
namespace p_c2_i {
#include "c2_i.inc"
}
namespace p_c2_j {
#include "c2_j.inc"
}
namespace p_c2_k {
#include "c2_k.inc"
}
namespace p_c2_l {
#include "c2_l.inc"
}
}

std::vector<audit_probe> audit_probes_c2() {
    return {
        {"c2_a", [] { audit_c2::p_c2_a::probe(); }},
        {"c2_b", [] { audit_c2::p_c2_b::probe(); }},
        {"c2_c", [] { audit_c2::p_c2_c::probe(); }},
        {"c2_d", [] { audit_c2::p_c2_d::probe(); }},
        {"c2_f", [] { audit_c2::p_c2_f::probe(); }},
        {"c2_g", [] { audit_c2::p_c2_g::probe(); }},
        {"c2_i", [] { audit_c2::p_c2_i::probe(); }},
        {"c2_j", [] { audit_c2::p_c2_j::probe(); }},
        {"c2_k", [] { audit_c2::p_c2_k::probe(); }},
        {"c2_l", [] { audit_c2::p_c2_l::probe(); }},
    };
}
