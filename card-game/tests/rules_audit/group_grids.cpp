// Rules audit group grids: found by testing whole tables of card properties against each other (see README.md here).
#include "audit.h"

#include <chrono>
#include <fstream>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace audit_grids_group {
#include "c2_h.h"
namespace p_grids_i6_a {
#include "grids_i6_a.inc"
}
namespace p_grids_i6_c {
#include "grids_i6_c.inc"
}
namespace p_grids_i6_e {
#include "grids_i6_e.inc"
}
namespace p_grids_i6_f {
#include "grids_i6_f.inc"
}
namespace p_grids_i7_a {
#include "grids_i7_a.inc"
}
namespace p_grids_i7_c {
#include "grids_i7_c.inc"
}
namespace p_grids_i8_a {
#include "grids_i8_a.inc"
}
namespace p_grids_i9_c {
#include "grids_i9_c.inc"
}
namespace p_grids_i9_d {
#include "grids_i9_d.inc"
}
namespace p_grids_i9_e {
#include "grids_i9_e.inc"
}
namespace p_grids_i9_f {
#include "grids_i9_f.inc"
}
namespace p_grids_i9_o {
#include "grids_i9_o.inc"
}
}

std::vector<audit_probe> audit_probes_grids() {
    return {
        {"grids_i6_a", [] { audit_grids_group::p_grids_i6_a::probe(); }},
        {"grids_i6_c", [] { audit_grids_group::p_grids_i6_c::probe(); }},
        {"grids_i6_e", [] { audit_grids_group::p_grids_i6_e::probe(); }},
        {"grids_i6_f", [] { audit_grids_group::p_grids_i6_f::probe(); }},
        {"grids_i7_a", [] { audit_grids_group::p_grids_i7_a::probe(); }},
        {"grids_i7_c", [] { audit_grids_group::p_grids_i7_c::probe(); }},
        {"grids_i8_a", [] { audit_grids_group::p_grids_i8_a::probe(); }},
        {"grids_i9_c", [] { audit_grids_group::p_grids_i9_c::probe(); }},
        {"grids_i9_d", [] { audit_grids_group::p_grids_i9_d::probe(); }},
        {"grids_i9_e", [] { audit_grids_group::p_grids_i9_e::probe(); }},
        {"grids_i9_f", [] { audit_grids_group::p_grids_i9_f::probe(); }},
        {"grids_i9_o", [] { audit_grids_group::p_grids_i9_o::probe(); }},
    };
}
