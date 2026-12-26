// Rules audit group samples1: found by testing whole tables of card properties against each other (see README.md here).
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

namespace audit_samples1_group {
#include "c2_h.h"
namespace p_samples1_k1_a {
#include "samples1_k1_a.inc"
}
namespace p_samples1_k1_b {
#include "samples1_k1_b.inc"
}
namespace p_samples1_k1_c {
#include "samples1_k1_c.inc"
}
namespace p_samples1_k1_d {
#include "samples1_k1_d.inc"
}
namespace p_samples1_k1_e {
#include "samples1_k1_e.inc"
}
namespace p_samples1_k1_f {
#include "samples1_k1_f.inc"
}
namespace p_samples1_k1_g {
#include "samples1_k1_g.inc"
}
namespace p_samples1_k1_x {
#include "samples1_k1_x.inc"
}
}

std::vector<audit_probe> audit_probes_samples1() {
    return {
        {"samples1_k1_a", [] { audit_samples1_group::p_samples1_k1_a::probe(); }},
        {"samples1_k1_b", [] { audit_samples1_group::p_samples1_k1_b::probe(); }},
        {"samples1_k1_c", [] { audit_samples1_group::p_samples1_k1_c::probe(); }},
        {"samples1_k1_d", [] { audit_samples1_group::p_samples1_k1_d::probe(); }},
        {"samples1_k1_e", [] { audit_samples1_group::p_samples1_k1_e::probe(); }},
        {"samples1_k1_f", [] { audit_samples1_group::p_samples1_k1_f::probe(); }},
        {"samples1_k1_g", [] { audit_samples1_group::p_samples1_k1_g::probe(); }},
        {"samples1_k1_x", [] { audit_samples1_group::p_samples1_k1_x::probe(); }},
    };
}
