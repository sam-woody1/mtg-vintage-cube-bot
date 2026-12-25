// Rules audit group c4 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_c4 {
#include "c4_util.h"
namespace p_c4_a {
#include "c4_a.inc"
}
namespace p_c4_b {
#include "c4_b.inc"
}
namespace p_c4_c {
#include "c4_c.inc"
}
namespace p_c4_d {
#include "c4_d.inc"
}
namespace p_c4_e {
#include "c4_e.inc"
}
namespace p_c4_f {
#include "c4_f.inc"
}
namespace p_c4_findings {
#include "c4_findings.inc"
}
namespace p_c4_g {
#include "c4_g.inc"
}
namespace p_c4_h {
#include "c4_h.inc"
}
namespace p_c4_i {
#include "c4_i.inc"
}
namespace p_c4_j {
#include "c4_j.inc"
}
namespace p_c4_k {
#include "c4_k.inc"
}
namespace p_c4_l {
#include "c4_l.inc"
}
namespace p_c4_m {
#include "c4_m.inc"
}
namespace p_c4_n {
#include "c4_n.inc"
}
namespace p_c4_o {
#include "c4_o.inc"
}
namespace p_c4_p {
#include "c4_p.inc"
}
namespace p_c4_q {
#include "c4_q.inc"
}
}

std::vector<audit_probe> audit_probes_c4() {
    return {
        {"c4_a", [] { audit_c4::p_c4_a::probe(); }},
        {"c4_b", [] { audit_c4::p_c4_b::probe(); }},
        {"c4_c", [] { audit_c4::p_c4_c::probe(); }},
        {"c4_d", [] { audit_c4::p_c4_d::probe(); }},
        {"c4_e", [] { audit_c4::p_c4_e::probe(); }},
        {"c4_f", [] { audit_c4::p_c4_f::probe(); }},
        {"c4_findings", [] { audit_c4::p_c4_findings::probe(); }},
        {"c4_g", [] { audit_c4::p_c4_g::probe(); }},
        {"c4_h", [] { audit_c4::p_c4_h::probe(); }},
        {"c4_i", [] { audit_c4::p_c4_i::probe(); }},
        {"c4_j", [] { audit_c4::p_c4_j::probe(); }},
        {"c4_k", [] { audit_c4::p_c4_k::probe(); }},
        {"c4_l", [] { audit_c4::p_c4_l::probe(); }},
        {"c4_m", [] { audit_c4::p_c4_m::probe(); }},
        {"c4_n", [] { audit_c4::p_c4_n::probe(); }},
        {"c4_o", [] { audit_c4::p_c4_o::probe(); }},
        {"c4_p", [] { audit_c4::p_c4_p::probe(); }},
        {"c4_q", [] { audit_c4::p_c4_q::probe(); }},
    };
}
