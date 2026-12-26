// Rules audit group knowledge: what a player may know: seen cards, looks and hidden cards (see README.md here).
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

namespace audit_knowledge_group {
#include "c2_h.h"
namespace p_knowledge_s1_a {
#include "knowledge_s1_a.inc"
}
namespace p_knowledge_s1_b {
#include "knowledge_s1_b.inc"
}
namespace p_knowledge_s1_h {
#include "knowledge_s1_h.inc"
}
namespace p_knowledge_s1_k {
#include "knowledge_s1_k.inc"
}
namespace p_knowledge_s1_m {
#include "knowledge_s1_m.inc"
}
}

std::vector<audit_probe> audit_probes_knowledge() {
    return {
        {"knowledge_s1_a", [] { audit_knowledge_group::p_knowledge_s1_a::probe(); }},
        {"knowledge_s1_b", [] { audit_knowledge_group::p_knowledge_s1_b::probe(); }},
        {"knowledge_s1_h", [] { audit_knowledge_group::p_knowledge_s1_h::probe(); }},
        {"knowledge_s1_k", [] { audit_knowledge_group::p_knowledge_s1_k::probe(); }},
        {"knowledge_s1_m", [] { audit_knowledge_group::p_knowledge_s1_m::probe(); }},
    };
}
