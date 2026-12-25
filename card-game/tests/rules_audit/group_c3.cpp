// Rules audit group c3 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_c3 {
#include "c3_util.h"
namespace p_c3_copies {
#include "c3_copies.inc"
}
namespace p_c3_faces {
#include "c3_faces.inc"
}
namespace p_c3_free {
#include "c3_free.inc"
}
namespace p_c3_green {
#include "c3_green.inc"
}
namespace p_c3_gy {
#include "c3_gy.inc"
}
namespace p_c3_last {
#include "c3_last.inc"
}
namespace p_c3_mana {
#include "c3_mana.inc"
}
namespace p_c3_misc {
#include "c3_misc.inc"
}
namespace p_c3_more {
#include "c3_more.inc"
}
namespace p_c3_red {
#include "c3_red.inc"
}
namespace p_c3_tok {
#include "c3_tok.inc"
}
}

std::vector<audit_probe> audit_probes_c3() {
    return {
        {"c3_copies", [] { audit_c3::p_c3_copies::probe(); }},
        {"c3_faces", [] { audit_c3::p_c3_faces::probe(); }},
        {"c3_free", [] { audit_c3::p_c3_free::probe(); }},
        {"c3_green", [] { audit_c3::p_c3_green::probe(); }},
        {"c3_gy", [] { audit_c3::p_c3_gy::probe(); }},
        {"c3_last", [] { audit_c3::p_c3_last::probe(); }},
        {"c3_mana", [] { audit_c3::p_c3_mana::probe(); }},
        {"c3_misc", [] { audit_c3::p_c3_misc::probe(); }},
        {"c3_more", [] { audit_c3::p_c3_more::probe(); }},
        {"c3_red", [] { audit_c3::p_c3_red::probe(); }},
        {"c3_tok", [] { audit_c3::p_c3_tok::probe(); }},
    };
}
