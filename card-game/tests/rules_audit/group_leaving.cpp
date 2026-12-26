// Rules audit group leaving: found by testing whole tables of card properties against each other (see README.md here).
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

namespace audit_leaving_group {
#include "c2_h.h"
namespace p_leaving_n1_p4 {
#include "leaving_n1_p4.inc"
}
namespace p_leaving_n1_p5 {
#include "leaving_n1_p5.inc"
}
}

std::vector<audit_probe> audit_probes_leaving() {
    return {
        {"leaving_n1_p4", [] { audit_leaving_group::p_leaving_n1_p4::probe(); }},
        {"leaving_n1_p5", [] { audit_leaving_group::p_leaving_n1_p5::probe(); }},
    };
}
