// Rules audit group reading: found by testing whole tables of card properties against each other (see README.md here).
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

namespace audit_reading_group {
#include "c2_h.h"
namespace p_reading_q1_a {
#include "reading_q1_a.inc"
}
namespace p_reading_q1_b {
#include "reading_q1_b.inc"
}
namespace p_reading_q1_c {
#include "reading_q1_c.inc"
}
namespace p_reading_q1_d {
#include "reading_q1_d.inc"
}
namespace p_reading_q2_a {
#include "reading_q2_a.inc"
}
namespace p_reading_q2_b {
#include "reading_q2_b.inc"
}
namespace p_reading_q2_c {
#include "reading_q2_c.inc"
}
namespace p_reading_q2_d {
#include "reading_q2_d.inc"
}
namespace p_reading_q4_a {
#include "reading_q4_a.inc"
}
namespace p_reading_q4_b {
#include "reading_q4_b.inc"
}
namespace p_reading_q4_c {
#include "reading_q4_c.inc"
}
namespace p_reading_q3_a {
#include "reading_q3_a.inc"
}
namespace p_reading_q3_b {
#include "reading_q3_b.inc"
}
namespace p_reading_q3_c {
#include "reading_q3_c.inc"
}
namespace p_reading_s2_a {
#include "reading_s2_a.inc"
}
namespace p_reading_s2_c {
#include "reading_s2_c.inc"
}
namespace p_reading_s3_a {
#include "reading_s3_a.inc"
}
namespace p_reading_s3_b {
#include "reading_s3_b.inc"
}
}

std::vector<audit_probe> audit_probes_reading() {
    return {
        {"reading_q1_a", [] { audit_reading_group::p_reading_q1_a::probe(); }},
        {"reading_q1_b", [] { audit_reading_group::p_reading_q1_b::probe(); }},
        {"reading_q1_c", [] { audit_reading_group::p_reading_q1_c::probe(); }},
        {"reading_q1_d", [] { audit_reading_group::p_reading_q1_d::probe(); }},
        {"reading_q2_a", [] { audit_reading_group::p_reading_q2_a::probe(); }},
        {"reading_q2_b", [] { audit_reading_group::p_reading_q2_b::probe(); }},
        {"reading_q2_c", [] { audit_reading_group::p_reading_q2_c::probe(); }},
        {"reading_q2_d", [] { audit_reading_group::p_reading_q2_d::probe(); }},
        {"reading_q4_a", [] { audit_reading_group::p_reading_q4_a::probe(); }},
        {"reading_q4_b", [] { audit_reading_group::p_reading_q4_b::probe(); }},
        {"reading_q4_c", [] { audit_reading_group::p_reading_q4_c::probe(); }},
        {"reading_q3_a", [] { audit_reading_group::p_reading_q3_a::probe(); }},
        {"reading_q3_b", [] { audit_reading_group::p_reading_q3_b::probe(); }},
        {"reading_q3_c", [] { audit_reading_group::p_reading_q3_c::probe(); }},
        {"reading_s2_a", [] { audit_reading_group::p_reading_s2_a::probe(); }},
        {"reading_s2_c", [] { audit_reading_group::p_reading_s2_c::probe(); }},
        {"reading_s3_a", [] { audit_reading_group::p_reading_s3_a::probe(); }},
        {"reading_s3_b", [] { audit_reading_group::p_reading_s3_b::probe(); }},
    };
}
