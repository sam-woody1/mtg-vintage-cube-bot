// Rules audit group r5a (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r5a {
#include "r5_common.h"
namespace p_r5_alt {
#include "r5_alt.inc"
}
namespace p_r5_copyface {
#include "r5_copyface.inc"
}
namespace p_r5_crew {
#include "r5_crew.inc"
}
namespace p_r5_day {
#include "r5_day.inc"
}
namespace p_r5_day2 {
#include "r5_day2.inc"
}
namespace p_r5_day3 {
#include "r5_day3.inc"
}
namespace p_r5_destroy {
#include "r5_destroy.inc"
}
namespace p_r5_down {
#include "r5_down.inc"
}
namespace p_r5_dt {
#include "r5_dt.inc"
}
namespace p_r5_faces {
#include "r5_faces.inc"
}
namespace p_r5_ident {
#include "r5_ident.inc"
}
namespace p_r5_kw1 {
#include "r5_kw1.inc"
}
namespace p_r5_kw10 {
#include "r5_kw10.inc"
}
namespace p_r5_kw2 {
#include "r5_kw2.inc"
}
namespace p_r5_kw3 {
#include "r5_kw3.inc"
}
}

std::vector<audit_probe> audit_probes_r5a() {
    return {
        {"r5_alt", [] { audit_r5a::p_r5_alt::probe(); }},
        {"r5_copyface", [] { audit_r5a::p_r5_copyface::probe(); }},
        {"r5_crew", [] { audit_r5a::p_r5_crew::probe(); }},
        {"r5_day", [] { audit_r5a::p_r5_day::probe(); }},
        {"r5_day2", [] { audit_r5a::p_r5_day2::probe(); }},
        {"r5_day3", [] { audit_r5a::p_r5_day3::probe(); }},
        {"r5_destroy", [] { audit_r5a::p_r5_destroy::probe(); }},
        {"r5_down", [] { audit_r5a::p_r5_down::probe(); }},
        {"r5_dt", [] { audit_r5a::p_r5_dt::probe(); }},
        {"r5_faces", [] { audit_r5a::p_r5_faces::probe(); }},
        {"r5_ident", [] { audit_r5a::p_r5_ident::probe(); }},
        {"r5_kw1", [] { audit_r5a::p_r5_kw1::probe(); }},
        {"r5_kw10", [] { audit_r5a::p_r5_kw10::probe(); }},
        {"r5_kw2", [] { audit_r5a::p_r5_kw2::probe(); }},
        {"r5_kw3", [] { audit_r5a::p_r5_kw3::probe(); }},
    };
}
