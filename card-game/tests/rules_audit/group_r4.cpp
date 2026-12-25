// Rules audit group r4 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r4 {
#include "r4_util.h"
namespace p_r4_actions1 {
#include "r4_actions1.inc"
}
namespace p_r4_actions2 {
#include "r4_actions2.inc"
}
namespace p_r4_actions3 {
#include "r4_actions3.inc"
}
namespace p_r4_actions4 {
#include "r4_actions4.inc"
}
namespace p_r4_draws {
#include "r4_draws.inc"
}
namespace p_r4_enter {
#include "r4_enter.inc"
}
namespace p_r4_last {
#include "r4_last.inc"
}
namespace p_r4_layers1 {
#include "r4_layers1.inc"
}
namespace p_r4_layers2 {
#include "r4_layers2.inc"
}
namespace p_r4_layers3 {
#include "r4_layers3.inc"
}
namespace p_r4_misc {
#include "r4_misc.inc"
}
namespace p_r4_replace1 {
#include "r4_replace1.inc"
}
namespace p_r4_t1 {
#include "r4_t1.inc"
}
namespace p_r4_vacuum {
#include "r4_vacuum.inc"
}
}

std::vector<audit_probe> audit_probes_r4() {
    return {
        {"r4_actions1", [] { audit_r4::p_r4_actions1::probe(); }},
        {"r4_actions2", [] { audit_r4::p_r4_actions2::probe(); }},
        {"r4_actions3", [] { audit_r4::p_r4_actions3::probe(); }},
        {"r4_actions4", [] { audit_r4::p_r4_actions4::probe(); }},
        {"r4_draws", [] { audit_r4::p_r4_draws::probe(); }},
        {"r4_enter", [] { audit_r4::p_r4_enter::probe(); }},
        {"r4_last", [] { audit_r4::p_r4_last::probe(); }},
        {"r4_layers1", [] { audit_r4::p_r4_layers1::probe(); }},
        {"r4_layers2", [] { audit_r4::p_r4_layers2::probe(); }},
        {"r4_layers3", [] { audit_r4::p_r4_layers3::probe(); }},
        {"r4_misc", [] { audit_r4::p_r4_misc::probe(); }},
        {"r4_replace1", [] { audit_r4::p_r4_replace1::probe(); }},
        {"r4_t1", [] { audit_r4::p_r4_t1::probe(); }},
        {"r4_vacuum", [] { audit_r4::p_r4_vacuum::probe(); }},
    };
}
