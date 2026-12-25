// Rules audit group r5b (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r5b {
#include "r5_common.h"
namespace p_r5_kw4 {
#include "r5_kw4.inc"
}
namespace p_r5_kw5 {
#include "r5_kw5.inc"
}
namespace p_r5_kw6 {
#include "r5_kw6.inc"
}
namespace p_r5_kw7 {
#include "r5_kw7.inc"
}
namespace p_r5_kw8 {
#include "r5_kw8.inc"
}
namespace p_r5_kw9 {
#include "r5_kw9.inc"
}
namespace p_r5_limits {
#include "r5_limits.inc"
}
namespace p_r5_lki {
#include "r5_lki.inc"
}
namespace p_r5_misc {
#include "r5_misc.inc"
}
namespace p_r5_prot {
#include "r5_prot.inc"
}
namespace p_r5_trample {
#include "r5_trample.inc"
}
namespace p_r5_two {
#include "r5_two.inc"
}
namespace p_r5_ward {
#include "r5_ward.inc"
}
namespace p_r5_ward2 {
#include "r5_ward2.inc"
}
namespace p_r5_will {
#include "r5_will.inc"
}
}

std::vector<audit_probe> audit_probes_r5b() {
    return {
        {"r5_kw4", [] { audit_r5b::p_r5_kw4::probe(); }},
        {"r5_kw5", [] { audit_r5b::p_r5_kw5::probe(); }},
        {"r5_kw6", [] { audit_r5b::p_r5_kw6::probe(); }},
        {"r5_kw7", [] { audit_r5b::p_r5_kw7::probe(); }},
        {"r5_kw8", [] { audit_r5b::p_r5_kw8::probe(); }},
        {"r5_kw9", [] { audit_r5b::p_r5_kw9::probe(); }},
        {"r5_limits", [] { audit_r5b::p_r5_limits::probe(); }},
        {"r5_lki", [] { audit_r5b::p_r5_lki::probe(); }},
        {"r5_misc", [] { audit_r5b::p_r5_misc::probe(); }},
        {"r5_prot", [] { audit_r5b::p_r5_prot::probe(); }},
        {"r5_trample", [] { audit_r5b::p_r5_trample::probe(); }},
        {"r5_two", [] { audit_r5b::p_r5_two::probe(); }},
        {"r5_ward", [] { audit_r5b::p_r5_ward::probe(); }},
        {"r5_ward2", [] { audit_r5b::p_r5_ward2::probe(); }},
        {"r5_will", [] { audit_r5b::p_r5_will::probe(); }},
    };
}
