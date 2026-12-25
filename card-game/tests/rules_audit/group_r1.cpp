// Rules audit group r1 (see README.md here): each file below is one probe, a namespace of its own.
#include "audit.h"

namespace audit_r1 {
#include "r1_c.h"
namespace p_r1_begin {
#include "r1_begin.inc"
}
namespace p_r1_copy {
#include "r1_copy.inc"
}
namespace p_r1_copy2 {
#include "r1_copy2.inc"
}
namespace p_r1_drain {
#include "r1_drain.inc"
}
namespace p_r1_draw {
#include "r1_draw.inc"
}
namespace p_r1_facedown {
#include "r1_facedown.inc"
}
namespace p_r1_faces {
#include "r1_faces.inc"
}
namespace p_r1_flash {
#include "r1_flash.inc"
}
namespace p_r1_hidden {
#include "r1_hidden.inc"
}
namespace p_r1_lands {
#include "r1_lands.inc"
}
namespace p_r1_last {
#include "r1_last.inc"
}
namespace p_r1_last2 {
#include "r1_last2.inc"
}
namespace p_r1_life {
#include "r1_life.inc"
}
namespace p_r1_lki {
#include "r1_lki.inc"
}
namespace p_r1_misc {
#include "r1_misc.inc"
}
namespace p_r1_name {
#include "r1_name.inc"
}
namespace p_r1_pause {
#include "r1_pause.inc"
}
namespace p_r1_priority {
#include "r1_priority.inc"
}
namespace p_r1_x {
#include "r1_x.inc"
}
namespace p_r1_zone {
#include "r1_zone.inc"
}
}

std::vector<audit_probe> audit_probes_r1() {
    return {
        {"r1_begin", [] { audit_r1::p_r1_begin::probe(); }},
        {"r1_copy", [] { audit_r1::p_r1_copy::probe(); }},
        {"r1_copy2", [] { audit_r1::p_r1_copy2::probe(); }},
        {"r1_drain", [] { audit_r1::p_r1_drain::probe(); }},
        {"r1_draw", [] { audit_r1::p_r1_draw::probe(); }},
        {"r1_facedown", [] { audit_r1::p_r1_facedown::probe(); }},
        {"r1_faces", [] { audit_r1::p_r1_faces::probe(); }},
        {"r1_flash", [] { audit_r1::p_r1_flash::probe(); }},
        {"r1_hidden", [] { audit_r1::p_r1_hidden::probe(); }},
        {"r1_lands", [] { audit_r1::p_r1_lands::probe(); }},
        {"r1_last", [] { audit_r1::p_r1_last::probe(); }},
        {"r1_last2", [] { audit_r1::p_r1_last2::probe(); }},
        {"r1_life", [] { audit_r1::p_r1_life::probe(); }},
        {"r1_lki", [] { audit_r1::p_r1_lki::probe(); }},
        {"r1_misc", [] { audit_r1::p_r1_misc::probe(); }},
        {"r1_name", [] { audit_r1::p_r1_name::probe(); }},
        {"r1_pause", [] { audit_r1::p_r1_pause::probe(); }},
        {"r1_priority", [] { audit_r1::p_r1_priority::probe(); }},
        {"r1_x", [] { audit_r1::p_r1_x::probe(); }},
        {"r1_zone", [] { audit_r1::p_r1_zone::probe(); }},
    };
}
