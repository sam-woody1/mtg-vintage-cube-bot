// Rules audit group c5 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_c5 {
#include "c5_env.h"
namespace p_c5_combat {
#include "c5_combat.inc"
}
namespace p_c5_leovold {
#include "c5_leovold.inc"
}
namespace p_c5_misc {
#include "c5_misc.inc"
}
namespace p_c5_misc2 {
#include "c5_misc2.inc"
}
namespace p_c5_misc3 {
#include "c5_misc3.inc"
}
namespace p_c5_misc4 {
#include "c5_misc4.inc"
}
namespace p_c5_pause {
#include "c5_pause.inc"
}
namespace p_c5_sin {
#include "c5_sin.inc"
}
}

std::vector<audit_probe> audit_probes_c5() {
    return {
        {"c5_combat", [] { audit_c5::p_c5_combat::probe(); }},
        {"c5_leovold", [] { audit_c5::p_c5_leovold::probe(); }},
        {"c5_misc", [] { audit_c5::p_c5_misc::probe(); }},
        {"c5_misc2", [] { audit_c5::p_c5_misc2::probe(); }},
        {"c5_misc3", [] { audit_c5::p_c5_misc3::probe(); }},
        {"c5_misc4", [] { audit_c5::p_c5_misc4::probe(); }},
        {"c5_pause", [] { audit_c5::p_c5_pause::probe(); }},
        {"c5_sin", [] { audit_c5::p_c5_sin::probe(); }},
    };
}
