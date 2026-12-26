// Rules audit group samples2: found by testing whole tables of card properties against each other (see README.md here).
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

namespace audit_samples2_group {
#include "c2_h.h"
namespace p_samples2_k2_a {
#include "samples2_k2_a.inc"
}
namespace p_samples2_k2_b {
#include "samples2_k2_b.inc"
}
namespace p_samples2_k2_c {
#include "samples2_k2_c.inc"
}
namespace p_samples2_k2_d {
#include "samples2_k2_d.inc"
}
namespace p_samples2_k2_e {
#include "samples2_k2_e.inc"
}
namespace p_samples2_k2_f {
#include "samples2_k2_f.inc"
}
namespace p_samples2_k2_s {
#include "samples2_k2_s.inc"
}
}

std::vector<audit_probe> audit_probes_samples2() {
    return {
        {"samples2_k2_a", [] { audit_samples2_group::p_samples2_k2_a::probe(); }},
        {"samples2_k2_b", [] { audit_samples2_group::p_samples2_k2_b::probe(); }},
        {"samples2_k2_c", [] { audit_samples2_group::p_samples2_k2_c::probe(); }},
        {"samples2_k2_d", [] { audit_samples2_group::p_samples2_k2_d::probe(); }},
        {"samples2_k2_e", [] { audit_samples2_group::p_samples2_k2_e::probe(); }},
        {"samples2_k2_f", [] { audit_samples2_group::p_samples2_k2_f::probe(); }},
        {"samples2_k2_s", [] { audit_samples2_group::p_samples2_k2_s::probe(); }},
    };
}
