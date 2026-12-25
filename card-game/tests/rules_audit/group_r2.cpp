// Rules audit group r2 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r2 {
#include "r2_common.h"
namespace p_r2_cards {
#include "r2_cards.inc"
}
namespace p_r2_clean {
#include "r2_clean.inc"
}
namespace p_r2_combat {
#include "r2_combat.inc"
}
namespace p_r2_legal {
#include "r2_legal.inc"
}
namespace p_r2_misc {
#include "r2_misc.inc"
}
namespace p_r2_model {
#include "r2_model.inc"
}
namespace p_r2_sba {
#include "r2_sba.inc"
}
namespace p_r2_turn {
#include "r2_turn.inc"
}
namespace p_r2_wasp {
#include "r2_wasp.inc"
}
}

std::vector<audit_probe> audit_probes_r2() {
    return {
        {"r2_cards", [] { audit_r2::p_r2_cards::probe(); }},
        {"r2_clean", [] { audit_r2::p_r2_clean::probe(); }},
        {"r2_combat", [] { audit_r2::p_r2_combat::probe(); }},
        {"r2_legal", [] { audit_r2::p_r2_legal::probe(); }},
        {"r2_misc", [] { audit_r2::p_r2_misc::probe(); }},
        {"r2_model", [] { audit_r2::p_r2_model::probe(); }},
        {"r2_sba", [] { audit_r2::p_r2_sba::probe(); }},
        {"r2_turn", [] { audit_r2::p_r2_turn::probe(); }},
        {"r2_wasp", [] { audit_r2::p_r2_wasp::probe(); }},
    };
}
