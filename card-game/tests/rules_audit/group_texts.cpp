// Rules audit group texts: more cube cards whose texts meet in ways nobody had tried (see README.md here).
#include "audit.h"

namespace audit_texts_group {
#include "c2_h.h"
namespace p_texts_a {
#include "texts_a.inc"
}
namespace p_texts_b {
#include "texts_b.inc"
}
namespace p_texts_c {
#include "texts_c.inc"
}
namespace p_texts_d {
#include "texts_d.inc"
}
}

std::vector<audit_probe> audit_probes_texts() {
    return {
        {"texts_a", [] { audit_texts_group::p_texts_a::probe(); }},
        {"texts_b", [] { audit_texts_group::p_texts_b::probe(); }},
        {"texts_c", [] { audit_texts_group::p_texts_c::probe(); }},
        {"texts_d", [] { audit_texts_group::p_texts_d::probe(); }},
    };
}
