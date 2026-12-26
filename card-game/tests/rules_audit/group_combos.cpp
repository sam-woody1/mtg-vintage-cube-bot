// Rules audit group combos: cube cards whose texts meet in ways nobody had tried (see README.md here).
#include "audit.h"

namespace audit_combos_group {
#include "c2_h.h"
namespace p_combo_a {
#include "combo_a.inc"
}
namespace p_combo_b {
#include "combo_b.inc"
}
namespace p_combo_d {
#include "combo_d.inc"
}
namespace p_combo_e {
#include "combo_e.inc"
}
namespace p_combo_g {
#include "combo_g.inc"
}
namespace p_combo_h {
#include "combo_h.inc"
}
namespace p_combo_i {
#include "combo_i.inc"
}
namespace p_combo_j {
#include "combo_j.inc"
}
namespace p_combo_k {
#include "combo_k.inc"
}
namespace p_combo_l {
#include "combo_l.inc"
}
namespace p_combo_m {
#include "combo_m.inc"
}
namespace p_combo_n {
#include "combo_n.inc"
}
namespace p_combo_o {
#include "combo_o.inc"
}
}

std::vector<audit_probe> audit_probes_combos() {
    return {
        {"combo_a", [] { audit_combos_group::p_combo_a::probe(); }},
        {"combo_b", [] { audit_combos_group::p_combo_b::probe(); }},
        {"combo_d", [] { audit_combos_group::p_combo_d::probe(); }},
        {"combo_e", [] { audit_combos_group::p_combo_e::probe(); }},
        {"combo_g", [] { audit_combos_group::p_combo_g::probe(); }},
        {"combo_h", [] { audit_combos_group::p_combo_h::probe(); }},
        {"combo_i", [] { audit_combos_group::p_combo_i::probe(); }},
        {"combo_j", [] { audit_combos_group::p_combo_j::probe(); }},
        {"combo_k", [] { audit_combos_group::p_combo_k::probe(); }},
        {"combo_l", [] { audit_combos_group::p_combo_l::probe(); }},
        {"combo_m", [] { audit_combos_group::p_combo_m::probe(); }},
        {"combo_n", [] { audit_combos_group::p_combo_n::probe(); }},
        {"combo_o", [] { audit_combos_group::p_combo_o::probe(); }},
    };
}
