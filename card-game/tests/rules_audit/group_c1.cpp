// Rules audit group c1 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_c1 {
#include "c1_util.h"
namespace p_c1_a {
#include "c1_a.inc"
}
namespace p_c1_b {
#include "c1_b.inc"
}
namespace p_c1_c {
#include "c1_c.inc"
}
namespace p_c1_d {
#include "c1_d.inc"
}
namespace p_c1_e {
#include "c1_e.inc"
}
namespace p_c1_f {
#include "c1_f.inc"
}
namespace p_c1_g {
#include "c1_g.inc"
}
namespace p_c1_h {
#include "c1_h.inc"
}
namespace p_c1_i {
#include "c1_i.inc"
}
namespace p_c1_j {
#include "c1_j.inc"
}
namespace p_c1_k {
#include "c1_k.inc"
}
namespace p_c1_l {
#include "c1_l.inc"
}
namespace p_c1_m {
#include "c1_m.inc"
}
namespace p_c1_n {
#include "c1_n.inc"
}
namespace p_c1_o {
#include "c1_o.inc"
}
namespace p_c1_p {
#include "c1_p.inc"
}
namespace p_c1_q {
#include "c1_q.inc"
}
namespace p_c1_r {
#include "c1_r.inc"
}
namespace p_c1_s {
#include "c1_s.inc"
}
namespace p_c1_t {
#include "c1_t.inc"
}
}

std::vector<audit_probe> audit_probes_c1() {
    return {
        {"c1_a", [] { audit_c1::p_c1_a::probe(); }},
        {"c1_b", [] { audit_c1::p_c1_b::probe(); }},
        {"c1_c", [] { audit_c1::p_c1_c::probe(); }},
        {"c1_d", [] { audit_c1::p_c1_d::probe(); }},
        {"c1_e", [] { audit_c1::p_c1_e::probe(); }},
        {"c1_f", [] { audit_c1::p_c1_f::probe(); }},
        {"c1_g", [] { audit_c1::p_c1_g::probe(); }},
        {"c1_h", [] { audit_c1::p_c1_h::probe(); }},
        {"c1_i", [] { audit_c1::p_c1_i::probe(); }},
        {"c1_j", [] { audit_c1::p_c1_j::probe(); }},
        {"c1_k", [] { audit_c1::p_c1_k::probe(); }},
        {"c1_l", [] { audit_c1::p_c1_l::probe(); }},
        {"c1_m", [] { audit_c1::p_c1_m::probe(); }},
        {"c1_n", [] { audit_c1::p_c1_n::probe(); }},
        {"c1_o", [] { audit_c1::p_c1_o::probe(); }},
        {"c1_p", [] { audit_c1::p_c1_p::probe(); }},
        {"c1_q", [] { audit_c1::p_c1_q::probe(); }},
        {"c1_r", [] { audit_c1::p_c1_r::probe(); }},
        {"c1_s", [] { audit_c1::p_c1_s::probe(); }},
        {"c1_t", [] { audit_c1::p_c1_t::probe(); }},
    };
}
