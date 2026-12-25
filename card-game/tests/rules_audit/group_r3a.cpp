// Rules audit group r3a (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r3a {
#include "r3_util.h"
namespace p_r3_a {
#include "r3_a.inc"
}
namespace p_r3_aa {
#include "r3_aa.inc"
}
namespace p_r3_b {
#include "r3_b.inc"
}
namespace p_r3_c {
#include "r3_c.inc"
}
namespace p_r3_d {
#include "r3_d.inc"
}
namespace p_r3_e {
#include "r3_e.inc"
}
namespace p_r3_f {
#include "r3_f.inc"
}
namespace p_r3_g {
#include "r3_g.inc"
}
namespace p_r3_h {
#include "r3_h.inc"
}
namespace p_r3_i {
#include "r3_i.inc"
}
namespace p_r3_j {
#include "r3_j.inc"
}
namespace p_r3_k {
#include "r3_k.inc"
}
namespace p_r3_l {
#include "r3_l.inc"
}
}

std::vector<audit_probe> audit_probes_r3a() {
    return {
        {"r3_a", [] { audit_r3a::p_r3_a::probe(); }},
        {"r3_aa", [] { audit_r3a::p_r3_aa::probe(); }},
        {"r3_b", [] { audit_r3a::p_r3_b::probe(); }},
        {"r3_c", [] { audit_r3a::p_r3_c::probe(); }},
        {"r3_d", [] { audit_r3a::p_r3_d::probe(); }},
        {"r3_e", [] { audit_r3a::p_r3_e::probe(); }},
        {"r3_f", [] { audit_r3a::p_r3_f::probe(); }},
        {"r3_g", [] { audit_r3a::p_r3_g::probe(); }},
        {"r3_h", [] { audit_r3a::p_r3_h::probe(); }},
        {"r3_i", [] { audit_r3a::p_r3_i::probe(); }},
        {"r3_j", [] { audit_r3a::p_r3_j::probe(); }},
        {"r3_k", [] { audit_r3a::p_r3_k::probe(); }},
        {"r3_l", [] { audit_r3a::p_r3_l::probe(); }},
    };
}
