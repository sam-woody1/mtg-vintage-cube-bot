#include "audit.h"

namespace audit_layers_group {
#include "c2_h.h"
namespace p_layers_a {
#include "layers_a.inc"
}
namespace p_layers_b {
#include "layers_b.inc"
}
namespace p_layers_c {
#include "layers_c.inc"
}
namespace p_layers_d {
#include "layers_d.inc"
}
namespace p_layers_e {
#include "layers_e.inc"
}
namespace p_layers_f {
#include "layers_f.inc"
}
namespace p_layers_g {
#include "layers_g.inc"
}
namespace p_layers_h {
#include "layers_h.inc"
}
namespace p_layers_i {
#include "layers_i.inc"
}
namespace p_layers_j {
#include "layers_j.inc"
}
namespace p_layers_k {
#include "layers_k.inc"
}
namespace p_layers_l {
#include "layers_l.inc"
}
namespace p_layers_m {
#include "layers_m.inc"
}
namespace p_layers_n {
#include "layers_n.inc"
}
namespace p_layers_o {
#include "layers_o.inc"
}
namespace p_layers_p {
#include "layers_p.inc"
}
namespace p_layers_q {
#include "layers_q.inc"
}
namespace p_layers_r {
#include "layers_r.inc"
}
}

std::vector<audit_probe> audit_probes_layers() {
    return {
        {"layers_a", [] { audit_layers_group::p_layers_a::probe(); }},
        {"layers_b", [] { audit_layers_group::p_layers_b::probe(); }},
        {"layers_c", [] { audit_layers_group::p_layers_c::probe(); }},
        {"layers_d", [] { audit_layers_group::p_layers_d::probe(); }},
        {"layers_e", [] { audit_layers_group::p_layers_e::probe(); }},
        {"layers_f", [] { audit_layers_group::p_layers_f::probe(); }},
        {"layers_g", [] { audit_layers_group::p_layers_g::probe(); }},
        {"layers_h", [] { audit_layers_group::p_layers_h::probe(); }},
        {"layers_i", [] { audit_layers_group::p_layers_i::probe(); }},
        {"layers_j", [] { audit_layers_group::p_layers_j::probe(); }},
        {"layers_k", [] { audit_layers_group::p_layers_k::probe(); }},
        {"layers_l", [] { audit_layers_group::p_layers_l::probe(); }},
        {"layers_m", [] { audit_layers_group::p_layers_m::probe(); }},
        {"layers_n", [] { audit_layers_group::p_layers_n::probe(); }},
        {"layers_o", [] { audit_layers_group::p_layers_o::probe(); }},
        {"layers_p", [] { audit_layers_group::p_layers_p::probe(); }},
        {"layers_q", [] { audit_layers_group::p_layers_q::probe(); }},
        {"layers_r", [] { audit_layers_group::p_layers_r::probe(); }},
    };
}
