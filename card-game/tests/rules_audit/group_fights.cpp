// Rules audit group fights: more cube cards whose texts meet in ways nobody had tried (see README.md here).
#include "audit.h"

namespace audit_fights_group {
#include "c2_h.h"
namespace p_fights_c1 {
#include "fights_c1.inc"
}
namespace p_fights_c2 {
#include "fights_c2.inc"
}
namespace p_fights_m1 {
#include "fights_m1.inc"
}
namespace p_fights_m2 {
#include "fights_m2.inc"
}
namespace p_fights_p1 {
#include "fights_p1.inc"
}
namespace p_fights_p2 {
#include "fights_p2.inc"
}
namespace p_fights_t1 {
#include "fights_t1.inc"
}
namespace p_fights_t2 {
#include "fights_t2.inc"
}
namespace p_fights_x1 {
#include "fights_x1.inc"
}
namespace p_fights_x2 {
#include "fights_x2.inc"
}
namespace p_fights_x3 {
#include "fights_x3.inc"
}
}

std::vector<audit_probe> audit_probes_fights() {
    return {
        {"fights_c1", [] { audit_fights_group::p_fights_c1::probe(); }},
        {"fights_c2", [] { audit_fights_group::p_fights_c2::probe(); }},
        {"fights_m1", [] { audit_fights_group::p_fights_m1::probe(); }},
        {"fights_m2", [] { audit_fights_group::p_fights_m2::probe(); }},
        {"fights_p1", [] { audit_fights_group::p_fights_p1::probe(); }},
        {"fights_p2", [] { audit_fights_group::p_fights_p2::probe(); }},
        {"fights_t1", [] { audit_fights_group::p_fights_t1::probe(); }},
        {"fights_t2", [] { audit_fights_group::p_fights_t2::probe(); }},
        {"fights_x1", [] { audit_fights_group::p_fights_x1::probe(); }},
        {"fights_x2", [] { audit_fights_group::p_fights_x2::probe(); }},
        {"fights_x3", [] { audit_fights_group::p_fights_x3::probe(); }},
    };
}
