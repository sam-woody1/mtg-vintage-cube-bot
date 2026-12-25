// Rules audit group r3b (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r3b {
#include "r3_util.h"
namespace p_r3_m {
#include "r3_m.inc"
}
namespace p_r3_o {
#include "r3_o.inc"
}
namespace p_r3_p {
#include "r3_p.inc"
}
namespace p_r3_q {
#include "r3_q.inc"
}
namespace p_r3_r {
#include "r3_r.inc"
}
namespace p_r3_s {
#include "r3_s.inc"
}
namespace p_r3_t {
#include "r3_t.inc"
}
namespace p_r3_u {
#include "r3_u.inc"
}
namespace p_r3_v {
#include "r3_v.inc"
}
namespace p_r3_w {
#include "r3_w.inc"
}
namespace p_r3_x {
#include "r3_x.inc"
}
namespace p_r3_y {
#include "r3_y.inc"
}
namespace p_r3_z {
#include "r3_z.inc"
}
}

std::vector<audit_probe> audit_probes_r3b() {
    return {
        {"r3_m", [] { audit_r3b::p_r3_m::probe(); }},
        {"r3_o", [] { audit_r3b::p_r3_o::probe(); }},
        {"r3_p", [] { audit_r3b::p_r3_p::probe(); }},
        {"r3_q", [] { audit_r3b::p_r3_q::probe(); }},
        {"r3_r", [] { audit_r3b::p_r3_r::probe(); }},
        {"r3_s", [] { audit_r3b::p_r3_s::probe(); }},
        {"r3_t", [] { audit_r3b::p_r3_t::probe(); }},
        {"r3_u", [] { audit_r3b::p_r3_u::probe(); }},
        {"r3_v", [] { audit_r3b::p_r3_v::probe(); }},
        {"r3_w", [] { audit_r3b::p_r3_w::probe(); }},
        {"r3_x", [] { audit_r3b::p_r3_x::probe(); }},
        {"r3_y", [] { audit_r3b::p_r3_y::probe(); }},
        {"r3_z", [] { audit_r3b::p_r3_z::probe(); }},
    };
}
